// Adds battery, noise control and a few switches to the AirPods' own page in Settings > Bluetooth.
// Settings loads this in place of its Bluetooth page's code, only when that page is opened; it loads Apple's and adds the rows.
// Nothing here runs otherwise. Talks to BTServer over notify(3), see aap/names.h.
#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#import <dlfcn.h>
#import <notify.h>
#import <fcntl.h>
#import <unistd.h>
#import "../aap/names.h"
#define REAL "/System/Library/PreferenceBundles/BluetoothSettings.bundle/BluetoothSettings"
@interface PSSpecifier : NSObject
+ (id)preferenceSpecifierNamed:(NSString *)n target:(id)t set:(SEL)s get:(SEL)g detail:(Class)d cell:(int)c edit:(Class)e;
+ (id)groupSpecifierWithName:(NSString *)n;
- (void)setProperty:(id)v forKey:(NSString *)k;
- (void)setValues:(NSArray *)v titles:(NSArray *)t;
@end
@interface NSObject (Page)
- (id)classicDevice; - (id)device; - (NSString *)address; - (BOOL)connected; - (unsigned)vendorId; - (unsigned)productId;
- (id)specifierForID:(NSString *)i; - (void)reloadSpecifierID:(NSString *)i; - (void)reloadSpecifiers;
@end
enum { LINKLIST = 2, VALUE = 4, SWITCH = 6 };  // Preferences' cell types
static int tStatus = -1, tSet = -1; static uint64_t st, shape; static unsigned want; static id page;  // page: not retained
static id (*was_specifiers)(id, SEL); static void (*was_dealloc)(id, SEL);
static unsigned level(int i) { unsigned v = (st >> (8 * i)) & 255; return v <= 100 ? v : 255; }
enum { NOISE, ONE, VOLUME, DOUBLE_L, DOUBLE_R, HOLD_L, HOLD_R, AUTO, ROWS };
static const struct { __unsafe_unretained NSString *name, *id; unsigned code, bit, mask; } R[ROWS] = {  // code: the AirPods' setting; bit, mask: where it is in the status
    { @"Noise Control", @"podfixNoise", 0x0d, 24, 7 }, { @"With One AirPod", @"podfixOne", 0x1b, 27, 3 }, { @"Personalized Volume", @"podfixVolume", 0x26, 29, 3 }, 
    { @"Left", @"podfixDL", 0, 0, 15 }, { @"Right", @"podfixDR", 0, 4, 15 }, { @"Left", @"podfixHL", 0, 8, 15 }, { @"Right", @"podfixHR", 0, 12, 15 }, { @"Connect Automatically", @"podfixAuto" } };
static unsigned keys(void) { uint16_t k; int f = open(KEYS, O_RDONLY); if (f < 0 || read(f, &k, 2) != 2) k = KEYS_USUAL; if (f >= 0) close(f); return k; }
static unsigned value(int i) { return i == AUTO ? 1 + !access(MANUAL, F_OK) : i >= HOLD_L && !(st >> 24 & 7) ? 0 : ((i >= DOUBLE_L ? keys() : st) >> R[i].bit) & R[i].mask; }  // 0 unknown; switches: 1 on, 2 off
static uint64_t look(void) {  // which rows there are
    uint64_t r = st >> 32 & 1; for (int i = 0; i < 3; i++) r |= (level(i) != 255) << (1 + i) | !!value(i) << (4 + i); return r;
}
static void ask(unsigned m) { if (tSet >= 0) { notify_set_state(tSet, m); notify_post(N_SET); } }
static id airpods(id self) {  // the device this page is about, if it is connected AirPods
    id d = nil; object_getInstanceVariable(self, "_device", (void **)&d);
    if (![d respondsToSelector:@selector(classicDevice)]) return nil;
    if (!(d = [d classicDevice])) return nil;
    if ([d respondsToSelector:@selector(device)] && ![d respondsToSelector:@selector(vendorId)]) d = [d device];
    if (![d respondsToSelector:@selector(vendorId)] || ![d respondsToSelector:@selector(productId)]) return nil;
    return [d connected] && [d vendorId] == 0x4c && ([d productId] & 0xff00) == 0x2000 ? d : nil;
}
static BOOL same(id d) {  // is it the one BTServer is talking about?
    unsigned b[6]; const char *a = [[d address] UTF8String];
    return a && sscanf(a, "%x%*c%x%*c%x%*c%x%*c%x%*c%x", b, b + 1, b + 2, b + 3, b + 4, b + 5) == 6 && (st >> 40) == (b[3] | b[4] << 8 | b[5] << 16);
}
static id bud(id self, SEL _c, id sp) {
    int i = [[sp performSelector:@selector(propertyForKey:) withObject:@"podfixBud"] intValue]; unsigned v = level(i);
    return v == 255 ? @"" : [NSString stringWithFormat:@"%u%%%@", v, (st >> (33 + i)) & 1 ? @" ⚡︎" : @""];
}
static int row(id sp) { return [[sp performSelector:@selector(propertyForKey:) withObject:@"podfixRow"] intValue]; }
static id get(id self, SEL _c, id sp) { int i = row(sp); return i == VOLUME || i == AUTO ? [NSNumber numberWithBool:value(i) == 1] : [NSNumber numberWithInt:i == NOISE && want ? want : value(i)]; }
static void stale(void *x) { if (want && x == (void *)(uintptr_t)want) { want = 0; [page reloadSpecifierID:R[NOISE].id]; } }  // the AirPods didn't take it
static void set(id self, SEL _c, id v, id sp) {
    int i = row(sp); unsigned x = [v intValue];
    if (i == AUTO) { if (x) unlink(MANUAL); else close(open(MANUAL, O_CREAT | O_WRONLY, 0644)); return; }
    if (i >= DOUBLE_L) {
        uint16_t k = (keys() & ~(15 << R[i].bit)) | x << R[i].bit; int f = open(KEYS, O_CREAT | O_WRONLY | O_TRUNC, 0644); if (f >= 0) { write(f, &k, 2); close(f); }
        ask(1 << 16 | k); return;
    }
    if (i == VOLUME) x = x ? 1 : 2;
    ask(R[i].code << 8 | x);
    if (i == NOISE) { want = x; dispatch_after_f(dispatch_time(DISPATCH_TIME_NOW, 4 * NSEC_PER_SEC), dispatch_get_main_queue(), (void *)(uintptr_t)want, stale); }
}
static id specifiers(id self, SEL _c) {
    NSMutableArray *a = was_specifiers(self, _c);
    if (page != self) { page = self; ask(0); }
    id d = airpods(self);
    if (!d || ![a respondsToSelector:@selector(insertObject:atIndex:)]) return a;
    notify_get_state(tStatus, &st); shape = look();
    for (id s in a) if ([[s performSelector:@selector(propertyForKey:) withObject:@"podfix"] boolValue]) return a;
    if (!(st >> 32 & 1) || !same(d)) return a;
    Class S = objc_getClass("PSSpecifier"); NSMutableArray *n = [NSMutableArray array]; id s;
    static NSString *const names[3] = { @"Left", @"Right", @"Case" };
    for (int i = 0; i < 3; i++) {
        if (level(i) == 255) continue;
        if (![n count]) { s = [S groupSpecifierWithName:@"Battery"]; [s setProperty:@YES forKey:@"podfix"]; [n addObject:s]; }
        s = [S preferenceSpecifierNamed:names[i] target:self set:nil get:@selector(podfixBud:) detail:nil cell:VALUE edit:nil];
        [s setProperty:[NSString stringWithFormat:@"podfixBud%d", i] forKey:@"id"]; [s setProperty:[NSNumber numberWithInt:i] forKey:@"podfixBud"]; [n addObject:s];
    }
    s = [S groupSpecifierWithName:nil]; [s setProperty:@YES forKey:@"podfix"]; [n addObject:s];
    for (int i = 0; i < ROWS; i++) {
        if (!value(i)) continue;
        if (i == DOUBLE_L || i == HOLD_L || i == AUTO) { s = [S groupSpecifierWithName:i == AUTO ? nil : i == DOUBLE_L ? @"Double Press" : @"Press and Hold"]; [s setProperty:@YES forKey:@"podfix"]; [n addObject:s]; }
        BOOL list = i != VOLUME && i != AUTO;
        s = [S preferenceSpecifierNamed:R[i].name target:self set:@selector(podfixSet:specifier:) get:@selector(podfixGet:) detail:list ? objc_getClass("PSListItemsController") : nil cell:list ? LINKLIST : SWITCH edit:nil];
        if (i == NOISE) [s setValues:@[@2, @4, @3, @1] titles:@[@"Noise Cancellation", @"Adaptive", @"Transparency", @"Off"]];
        if (i == ONE) [s setValues:@[@2, @1] titles:@[@"Automatic", @"Keep Noise Cancellation"]];  // automatic: the AirPods change to Transparency
        if (i >= DOUBLE_L && list) {
            NSArray *v = @[@(FORWARD), @(BACKWARD), @(TOGGLE), @(NOTHING)], *t = @[@"Next Track", @"Previous Track", @"Play/Pause", @"Off"];
            if (i >= HOLD_L) { v = [@[@(NATIVE)] arrayByAddingObjectsFromArray:v]; t = [@[@"Noise Control"] arrayByAddingObjectsFromArray:t]; }
            [s setValues:v titles:t];
        }
        [s setProperty:R[i].id forKey:@"id"]; [s setProperty:[NSNumber numberWithInt:i] forKey:@"podfixRow"]; [n addObject:s];
    }
    [a insertObjects:n atIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0, [n count])]];
    return a;
}
static void gone(id self, SEL _c) { if (page == self) page = nil; was_dealloc(self, _c); }
static void changed(void) {
    want = 0; notify_get_state(tStatus, &st); if (!page) return;
    if (look() != shape) {
        if ([[(UIViewController *)page navigationController] topViewController] == page) [page reloadSpecifiers];  // not while choosing a mode
        return;
    }
    for (NSString *i in @[@"podfixBud0", @"podfixBud1", @"podfixBud2", @"podfixNoise", @"podfixOne", @"podfixVolume"]) if ([page specifierForID:i]) [page reloadSpecifierID:i];
}
__attribute__((constructor)) static void load(void) {
    if (!dlopen(REAL, RTLD_NOW | RTLD_GLOBAL)) return;
    Class c = objc_getClass("BTSDeviceConfigController"), S = objc_getClass("PSSpecifier");
    Method m = class_getInstanceMethod(c, @selector(specifiers)), z = class_getInstanceMethod(c, sel_registerName("dealloc"));
    if (!m || !z || !objc_getClass("PSListItemsController") || ![S respondsToSelector:@selector(preferenceSpecifierNamed:target:set:get:detail:cell:edit:)] || ![S respondsToSelector:@selector(groupSpecifierWithName:)]
        || ![S instancesRespondToSelector:@selector(setValues:titles:)] || ![S instancesRespondToSelector:@selector(setProperty:forKey:)] || ![c instancesRespondToSelector:@selector(reloadSpecifierID:)] || ![c instancesRespondToSelector:@selector(specifierForID:)]) return;
    if (notify_register_check(N_SET, &tSet) || notify_register_dispatch(N_STATUS, &tStatus, dispatch_get_main_queue(), ^(int t) { changed(); })) return;
    class_addMethod(c, @selector(podfixBud:), (IMP)bud, "@@:@"); class_addMethod(c, @selector(podfixGet:), (IMP)get, "@@:@"); class_addMethod(c, @selector(podfixSet:specifier:), (IMP)set, "v@:@@");
    was_dealloc = (void *)method_setImplementation(z, (IMP)gone); was_specifiers = (void *)method_setImplementation(m, (IMP)specifiers);
}
