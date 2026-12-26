// AirPods fix for the iPod touch 5 on iOS 9.3.5: corrects two bugs in the running Bluetooth daemon (BTServer).
// Nothing on disk is changed and no Substrate is needed. Restarting BTServer undoes it.
// The two causes and their addresses were found by Pod Revive (github.com/qcom-toolbox/air-pod-legacy-fix, GPL-3.0).
// podfix once | watch | status | undo
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <sys/sysctl.h>
#include <sys/event.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <time.h>
#include "aap/names.h"
#include "stub.h"  // stub[], STUB_LITS

enum { BASE = 0x4000, CAVE = 0x53c0, CAVE_END = 0x54e0, STATE = 0x1c7ce0, SEND = 0x266a4, CLOCK = 0x1afb80, LOCK = 0xdf67c };
#define SITES 7
#define CALLS 5 // the first ones become calls into our code; bl() fills them in
static const struct { uint32_t at; int n; uint8_t was[14], now[14]; uint32_t to; } P[SITES] = {
    { 0xb2d2c, 4, { 0x73,0xf7,0xba,0xfc }, { 0 }, CAVE },   // the two sends of an audio packet
    { 0xb2dfc, 4, { 0x73,0xf7,0x52,0xfc }, { 0 }, CAVE },
    { 0x116b5c, 4, { 0xc8,0xf7,0x8e,0xfd }, { 0 }, CAVE + STUB_HEARD },   // playback state on its way to the headphones
    { 0x115b56, 4, { 0x04,0xf0,0xff,0xfe }, { 0 }, CAVE + STUB_EVENT },   // button from the headphones, on its way to iOS
    { 0xb2ab6, 4, { 0x41,0x46,0xd8,0x47 }, { 0 }, CAVE + STUB_NAMED },   // headphones' name on its way to the audio system
    { 0x196c15, 7, "\0+XAPL", "\0+XAPQ" },              // unknown command: we answer ERROR like a basic phone
    { 0x196c1b, 14, "\0+IPHONEACCEV", "\0+IPHONEACCEQ" },
};
static void bl(uint32_t from, uint32_t to, uint8_t *o) {
    int32_t d = (int32_t)(to - (from + 4)); uint32_t s = d < 0, i1 = (d >> 23) & 1, i2 = (d >> 22) & 1;
    uint16_t a = 0xf000 | s << 10 | ((d >> 12) & 0x3ff), b = 0xd000 | (!(i1 ^ s)) << 13 | (!(i2 ^ s)) << 11 | ((d >> 1) & 0x7ff);
    o[0] = a; o[1] = a >> 8; o[2] = b; o[3] = b >> 8;
}
static pid_t find(void) {
    int m[4] = { CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0 }; size_t n = 0; pid_t r = 0;
    if (sysctl(m, 4, NULL, &n, NULL, 0)) return 0;
    n += n / 4; struct kinfo_proc *p = malloc(n); if (!p) return 0;
    if (!sysctl(m, 4, p, &n, NULL, 0))
        for (size_t i = 0; i < n / sizeof *p; i++) if (!strcmp(p[i].kp_proc.p_comm, "BTServer")) r = p[i].kp_proc.p_pid;
    free(p); return r;
}
static int rd(task_t t, vm_address_t a, void *b, vm_size_t n) { vm_size_t g = 0; return !vm_read_overwrite(t, a, n, (vm_address_t)b, &g) && g == n; }
static int wr(task_t t, vm_address_t a, const void *b, vm_size_t n) {
    vm_address_t p = a & ~0xfffu; vm_size_t s = ((a + n + 0xfff) & ~0xfffu) - p;
    if (vm_protect(t, p, s, FALSE, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY)) return 0;
    int ok = !vm_write(t, a, (vm_offset_t)b, (mach_msg_type_number_t)n);
    vm_machine_attribute_val_t v = MATTR_VAL_CACHE_FLUSH; vm_machine_attribute(t, a, n, MATTR_CACHE, &v);
    return !vm_protect(t, p, s, FALSE, VM_PROT_READ | VM_PROT_EXECUTE) && ok;
}
static int slide(task_t t, uint32_t *out) {
    vm_address_t a = 0; vm_size_t s; natural_t d = 0;
    for (int i = 0; i < 400; i++, a += s) {
        struct vm_region_submap_info_64 r; mach_msg_type_number_t c = VM_REGION_SUBMAP_INFO_COUNT_64;
        if (vm_region_recurse_64(t, &a, &s, &d, (vm_region_recurse_info_t)&r, &c)) return 0;
        uint32_t h[4]; if (rd(t, a, h, sizeof h) && h[0] == 0xfeedface && h[3] == 2) { *out = (uint32_t)a - BASE; return 1; }
    }
    return 0;
}
#include "aap/load.h"
// 0 done, 1 already done, <0 left alone
static int work(pid_t pid, const char *mode) {
    task_t t; kern_return_t k = task_for_pid(mach_task_self(), pid, &t);
    if (k) { printf("no access to BTServer: %d\n", k); return -1; }
    uint32_t sl; int r = -2, applied = 0, stock = 0; uint8_t b[16], now[SITES][14], code[sizeof stub];
    if (!slide(t, &sl)) { puts("BTServer's code not found"); goto end; }
    for (int i = 0; i < SITES; i++) {
        memcpy(now[i], P[i].now, 14); if (i < CALLS) bl(P[i].at, P[i].to, now[i]);
        if (!rd(t, P[i].at + sl, b, P[i].n)) goto end;
        // the two names share a NUL, so compare each without its last byte's neighbour
        if (!memcmp(b, P[i].was, P[i].n)) stock++; else if (!memcmp(b, now[i], P[i].n)) applied++;
    }
    if (!strcmp(mode, "status")) {
        uint32_t s[19] = { 0 }; rd(t, STATE + sl, s, sizeof s);
        printf("pid %d: %s, %u audio packets, %u gaps, timestamp %u, %s, playback state %u\n", pid, applied == SITES ? "fixed" : stock == SITES ? "stock" : "unknown",
               s[4], s[5], s[1], !s[4] ? "no audio yet" : s[6] == 0x9c ? "SBC" : "AAC", s[7]);
        if (s[10]) {
            uint32_t now = (uint32_t)(mach_absolute_time() >> 10); printf("%u single presses, seconds ago:", s[10]);
            for (uint32_t i = s[10] > 8 ? s[10] - 7 : 1; i <= s[10]; i++) printf(" %.1f %s", (now - s[11 + (i & 7)]) / 23437.5, s[11 + (i & 7)] & 1 ? "play" : "pause");
            puts("");
        }
        uint32_t a = channel_state(t, sl); static State c;
        if (applied == SITES && a && rd(t, a, &c, sizeof c)) {
            printf("AirPods channel: %s, %u passed on, battery", c.stage == 6 ? "open" : c.stage == 9 ? "refused" : "not open", c.presses);
            for (int i = 0; i < 3; i++) { printf(i == 0 ? " left " : i == 1 ? ", right " : ", case "); if (c.stage == 6 && c.bud[i] && c.bud[i] <= 100) printf("%u%%", c.bud[i]); else printf("?"); }
            printf(", iOS told %u%%, firmware %.23s, %s\nplay/pause: %u taken by iOS, %u refused\n", c.shown, c.fw[0] ? (char *)c.fw : "?", c.own ? "ours" : "shared", c.orders, c.refused);
        }
        r = 0; goto end;
    }
    int undo = !strcmp(mode, "undo");
    if ((undo ? stock : applied) == SITES) { r = 1; goto end; }
    if ((undo ? applied : stock) != SITES) { printf("unknown BTServer (%d stock, %d fixed): left alone\n", stock, applied); r = -3; goto end; }
    if (undo) {  // let the AirPods have their settings back; needs audio playing, so don't wait long
        uint32_t a = channel_state(t, sl), off = 0; static State c;
        if (a) vm_write(t, a, (vm_offset_t)&off, 4);
        for (int i = 0; a && i < 15 && rd(t, a, &c, sizeof c) && (c.cid || c.job); i++) usleep(100000);
    } else {
        uint8_t z[CAVE_END - CAVE]; if (!rd(t, CAVE + sl, z, sizeof z)) goto end;
        int ours = !memcmp(z, stub, 12);  // left by undo, perhaps of another version; not in use, as every call site is stock
        for (unsigned i = 0; !ours && i < sizeof z; i++) if (z[i]) { puts("space for the code is taken: left alone"); goto end; }
        memcpy(code, stub, sizeof stub);
        uint32_t e = channel(t, sl); if (!e) puts("AirPods channel not available");
        uint32_t l[6] = { CLOCK + sl, STATE + sl, e ? e : (SEND + sl) | 1, e ? e - ENTRY + HEARD : (LOCK + sl) | 1, e ? e - ENTRY + PRESSED : (EVENT + sl) | 1, e ? e - ENTRY + NAMED : 0 }; memcpy(code + STUB_LITS, l, sizeof l);
    }
    if (task_suspend(t)) goto end;
    int ok = undo || wr(t, CAVE + sl, code, sizeof code), i;
    for (i = 0; ok && i < SITES; i++) ok = wr(t, P[i].at + sl, undo ? P[i].was : now[i], P[i].n);
    if (!ok && !undo) while (i-- > 0) wr(t, P[i].at + sl, P[i].was, P[i].n);  // all or nothing
    task_resume(t);
    r = ok ? 0 : -4; if (!ok) puts("could not write to BTServer");
end:
    mach_port_deallocate(mach_task_self(), t); return r;
}
int main(int c, char **v) {
    const char *m = c > 1 ? v[1] : "";
    if (strcmp(m, "once") && strcmp(m, "watch") && strcmp(m, "status") && strcmp(m, "undo")) { puts("podfix once | watch | status | undo"); return 2; }
    mach_timebase_info_data_t tb; mach_timebase_info(&tb);
    if (tb.numer != 125 || tb.denom != 3) { printf("clock is %u/%u, not 24 MHz: left alone\n", tb.numer, tb.denom); return 1; }
    if (strcmp(m, "watch")) {
        pid_t p = find(); if (!p) { puts("BTServer isn't running"); return 1; }
        int r = work(p, m); if (strcmp(m, "status")) printf("%s: %s\n", m, r == 0 ? "done" : r == 1 ? "nothing to do" : "failed");
        return r < 0;
    }
    int q = kqueue(), gone = 0, fd = -1, tok = 0; time_t last = 0; struct kevent e;
    signal(SIGCHLD, SIG_IGN);
    if (!notify_register_file_descriptor("com.apple.iokit.hid.displayStatus", &fd, 0, &tok)) { EV_SET(&e, fd, EVFILT_READ, EV_ADD, 0, 0, NULL); kevent(q, &e, 1, NULL, 0, NULL); }
    for (;;) {  // sleeps until BTServer exits, then fixes the new one, or until the screen turns on
        pid_t p = find(); if (!p) { usleep(gone++ < 100 ? 50000 : 2000000); continue; }
        gone = 0;
        for (int i = 0; i < 5 && work(p, "once") < 0; i++) sleep(1);
        EV_SET(&e, p, EVFILT_PROC, EV_ADD | EV_ONESHOT, NOTE_EXIT, 0, NULL);
        if (kevent(q, &e, 1, NULL, 0, NULL) < 0) { sleep(2); continue; }
        while (kevent(q, NULL, 0, &e, 1, NULL) == 1 && e.filter == EVFILT_READ) {
            char b[64]; uint64_t on = 0; read(fd, b, sizeof b); notify_get_state(tok, &on);
            if (on != 1 || time(NULL) - last < 20 || !access(MANUAL, F_OK)) continue;
            last = time(NULL); pid_t c; char *a[] = { "/usr/libexec/podfix-connect", NULL }; posix_spawn(&c, a[0], NULL, NULL, a, NULL);
        }
        usleep(20000);
    }
}
