// Asks iOS to connect paired AirPods, once. podfix runs it when the screen turns on; it leaves again within seconds.
// Does nothing while sound is playing or other headphones are connected.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <dlfcn.h>
#import <unistd.h>
@interface NSObject (Bluetooth)
+ (id)sharedInstance; - (BOOL)available; - (BOOL)enabled; - (BOOL)audioConnected; - (NSArray *)pairedDevices;
- (unsigned)vendorId; - (unsigned)productId; - (BOOL)connected; - (void)connect;
@end
#define WAIT(s, x) for (int i = 0; i < (s) * 10 && !(x); i++) [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.1]]
int main(void) { @autoreleasepool {
    alarm(20); __block int playing = -1;
    void *r = dlopen("/System/Library/PrivateFrameworks/MediaRemote.framework/MediaRemote", RTLD_LAZY);
    void (*ask)(dispatch_queue_t, void (^)(BOOL)) = r ? dlsym(r, "MRMediaRemoteGetNowPlayingApplicationIsPlaying") : NULL;
    if (!ask || !dlopen("/System/Library/PrivateFrameworks/BluetoothManager.framework/BluetoothManager", RTLD_LAZY)) return 1;
    ask(dispatch_get_main_queue(), ^(BOOL y) { playing = y; });
    id m = [objc_getClass("BluetoothManager") sharedInstance];
    WAIT(3, playing >= 0 && [m enabled] && [[m pairedDevices] count]);  // the list comes a little after iOS answers
    if (playing || ![m available] || ![m enabled] || [m audioConnected]) return 0;
    for (id d in [m pairedDevices]) {
        if ([d vendorId] != 0x4c || ([d productId] & 0xff00) != 0x2000) continue;
        [d connect]; WAIT(7, [d connected]);
        if ([d connected]) break;
    }
} return 0; }
