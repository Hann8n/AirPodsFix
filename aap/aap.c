// Runs inside BTServer. Opens Apple's AirPods control channel (L2CAP 0x1001), says hello, asks for reports and keeps them.
// Protocol: LibrePods' documentation (GPL-3.0). Way in: yaay's airpods-ios6 (MIT). By itself it changes who handles double and triple press (closing puts that back) and which device owns the AirPods; the rest only when asked in Settings.
// Driven by what happens, not by polling: heard() runs when headphones connect or playback changes, the callbacks when the AirPods answer,
// tick() as each audio packet is sent (only for retries). tick() and the callbacks run with iOS's Bluetooth lock held; jobs take it themselves.
#include "aap.h"
#include "names.h"
typedef void (*Ready)(uint16_t, uint16_t, uint16_t, int);
typedef void (*Closed)(uint16_t, int);
typedef void (*Received)(uint16_t, const uint8_t *, uint16_t);
typedef void (*Sent)(uint16_t, const uint8_t *, uint16_t, int);
typedef int (*Connect)(Ready, Closed, Received, uint32_t, const uint8_t *, const void *, uint16_t *, const void *);
typedef int (*Write)(Sent, uint32_t, void *, const uint8_t *, uint32_t);
typedef int (*Close)(uint32_t);
__attribute__((used, visibility("default"))) const volatile struct { uint32_t magic; Links l; } links = { LINKS_MAGIC, { 0 } };
#define L links.l
static const uint8_t hello[16] = { 0,0,4,0,1,0,2 }, subscribe[10] = { 4,0,4,0,15,0,255,255,255,255 };
static const uint8_t features[14] = { 4,0,4,0,0x4d,0,0xd7 };  // what this device can do, as LibrePods puts it; the AirPods seem to need it
enum { PLAY = 501, STOP = 502, NEXT = 505, BACK = 504, S = 23438, PAUSE = 130, LONG = 13000, SETTLE = 90 };  // iOS's events for AVRCP forward and back; about 3 s and 5 min of audio packets
static void *device(State *s) { return ((void *(*)(void *, const uint8_t *, int))L.find)(((void *(*)(void))L.devices)(), s->peer, 1); }
static const char n_status[] = N_STATUS, n_wish[] = N_SET;
static uint64_t status(const volatile State *s) {
    if (s->stage != 6) return 0;
    uint32_t lo = s->bud[0] | s->bud[1] << 8 | s->bud[2] << 16 | (s->mode & 7) << 24 | (s->one & 3) << 27 | (s->vol & 3) << 29, hi = 1 | s->charging << 1 | s->peer[3] << 8 | s->peer[4] << 16 | (uint32_t)s->peer[5] << 24;
    return (uint64_t)hi << 32 | lo;
}
// Over plain Bluetooth, AirPods add " - Find My" to their name. On this channel they give it clean; set it as iOS does after asking a headset its name.
static void rename(State *s) {
    void *d = device(s); if (!d) return;
    uint32_t to[8], is[8]; int32_t t[2]; int64_t when[2];
    uint32_t n = 0; while (n < 63 && s->name[n]) n++;
    ((void (*)(void *, const char *, uint32_t, int))L.name_new)(to, s->name, n, 1);  // 1: UTF-8, as names from headsets are
    ((void (*)(void *, void *))L.name_get)(is, d);
    if (((int (*)(void *, void *))L.name_diff)(is, to)) {
        ((void (*)(void *))L.stamp)(t); when[0] = t[0]; when[1] = (int16_t)t[1];
        ((void (*)(void *, void *, void *))L.name_set)(d, to, when); ((void (*)(void *, void *))L.name_say)(0, d);
    }
    ((void (*)(void *))L.name_free)(is); ((void (*)(void *))L.name_free)(to);
}
// The audio system (Control Center, Music) copies the name once, on connecting, which for new AirPods is before that. s: a libc++ string.
__attribute__((used, visibility("default"))) void named(uint8_t *s) {
    static const char end[10] = { ' ', '-', ' ', 'F', 'i', 'n', 'd', ' ', 'M', 'y' };
    int big = s[0] & 1; uint32_t n = big ? *(uint32_t *)(s + 4) : s[0] >> 1; char *p = big ? *(char **)(s + 8) : (char *)s + 1;
    if (n <= 10) return; n -= 10; for (int i = 0; i < 10; i++) if (p[n + i] != end[i]) return;
    p[n] = 0; if (big) *(uint32_t *)(s + 4) = n; else s[0] = n << 1;
}
// Tells iOS the level, as its own handler for headsets that report battery does, and Settings the rest. On a queue, without the Bluetooth lock.
static void tell(void *x) {
    volatile State *s = x;
    do {
        s->job = 1; uint32_t v = s->level;
        if (s->naming) { s->naming = 0; rename((State *)s); }
        if (v != s->shown) {
            void *d = device((State *)s);
            if (d) {
                if (v) ((void (*)(void *, uint32_t))L.set_level)(d, v); else ((void (*)(void *))L.no_level)(d);
                ((void (*)(void *, void *))L.notify)(((void *(*)(void))L.battery)(), d);
            }
            s->shown = v;
        }
        uint64_t p = status(s);
        if (p != s->told && s->known == 2) { s->told = p; ((int (*)(int, uint64_t))L.n_set)(s->status, p); ((int (*)(const char *))L.n_post)(n_status); }
        s->job = 0;
    } while (s->naming || s->level != s->shown || (s->known == 2 && status(s) != s->told));
}
static void publish(State *s) {
    if (s->job || (!s->naming && s->level == s->shown && (s->known != 2 || status(s) == s->told))) return;
    s->job = 1; ((void (*)(void *, void *, void (*)(void *)))L.async_f)(((void *(*)(long, unsigned long))L.global_queue)(0, 0), s, tell);
}
static void level(State *s, uint32_t v) { s->level = v; publish(s); }
static void step(State *s);
static void lost(State *s, int why) { s->worn = s->paused = 0; s->own = s->claim = s->sound = 0; s->cid = 0; s->busy = 0; s->wish = s->mode = s->one = s->vol = 0; s->result = why; s->fails = s->stage == 6 ? 0 : s->fails + 1; s->stage = s->fails < 5 ? 0 : 9; s->wait = s->ticks + (s->stage ? LONG : PAUSE); level(s, 0); }
static void ready(uint16_t c, uint16_t in, uint16_t out, int st) { State *s = L.s; if (s->stage != 1) return; if (st) { lost(s, st); return; } s->cid = c; s->stage = 2; step(s); }
static void closed(uint16_t c, int why) { State *s = L.s; if (!s->cid || c != s->cid) return; s->closes++; lost(s, why); }
static void sent(uint16_t c, const uint8_t *b, uint16_t n, int st) { State *s = L.s; if (c != s->cid) return; s->busy = 0; if (st) s->result = st; step(s); }
static uint32_t now(void) { return (uint32_t)(((uint64_t (*)(void))L.clock)() >> 10); }  // S a second, as in stub.s
// Play, pause and the switch between them go to MediaRemote, as the lock screen's own buttons do: the music app knows whether it plays.
// iOS's way for headphone buttons only has "play" and "pause", and its report of which is due can be seconds late
// or stop: it comes from BTAvrcp, which iOS ends when memory runs out (seen 2026-12-26).
enum { MR_PLAY, MR_PAUSE, MR_TOGGLE, MR_NEXT = 4, MR_BACK = 5 };
static void order(void *x) {  // on a queue
    State *s = L.s; uint32_t c = (uint32_t)x - 1;
    if (!s->mr) { void *h = ((void *(*)(const char *, int))L.dlopen)("/System/Library/PrivateFrameworks/MediaRemote.framework/MediaRemote", 1); if (h) s->mr = ((uint32_t (*)(void *, const char *))L.dlsym)(h, "MRMediaRemoteSendCommand"); }
    if (s->mr && ((uint8_t (*)(uint32_t, void *))s->mr)(c, 0)) { s->orders++; return; }
    s->refused++; if (c == MR_TOGGLE) c = ((volatile uint32_t *)L.player)[8] == 1 ? MR_PLAY : MR_PAUSE;  // iOS's usual way, as best we know
    if (s->from) ((void (*)(void *, void *, uint32_t))L.event)(((void *(*)(void))L.manager)(), s->from, c == MR_PLAY ? PLAY : c == MR_PAUSE ? STOP : c == MR_NEXT ? NEXT : BACK);
}
static void media(State *s, void *from, uint32_t c) { s->from = from; ((void (*)(void *, void *, void (*)(void *)))L.async_f)(((void *(*)(long, unsigned long))L.global_queue)(0, 0), (void *)(c + 1), order); }
static void toggle(State *s, void *from) {
    volatile uint32_t *p = (uint32_t *)L.player; uint32_t t = now(), is = t - p[9] < 3 * S ? p[8] : t - p[3] < S ? p[7] : 0, to = is == 1 ? 2 : 1;
    p[7] = p[8] = to; p[9] = t; uint32_t n = p[10] + 1; p[10] = n; p[11 + (n & 7)] = (t & ~1u) | (to & 1);  // for ears(), status and the fallback
    media(s, from, MR_TOGGLE);
}
// In place of iOS's routine that acts on a headphone button. AirPods send "pause" or "play" by what iOS last told them, up to a second late,
// so a quick second press repeats the first (seen 2026-12-26). As with a wired button, a press just means the other one.
__attribute__((used, visibility("default"))) void pressed(void *manager, void *from, uint32_t e) {
    State *s = L.s;
    if (e == PLAY || (e == STOP && s->stage == 6 && now() - s->removed > S && from == device(s))) toggle(s, from); else ((void (*)(void *, void *, uint32_t))L.event)(manager, from, e);
}
// Reported to us: double press (6), triple press (7, always back) and, if Settings gave it another job, press and hold (8).
static void stem(State *s, uint32_t kind, int right) {
    void *d = device(s); uint32_t a = kind == 7 ? BACKWARD : s->keys >> (kind == 8 ? 8 : 0) >> (right ? 4 : 0) & 15; if (!d) return;
    s->presses++;
    if (a == BACKWARD || a == FORWARD) media(s, d, a == FORWARD ? MR_NEXT : MR_BACK); else if (a == TOGGLE) toggle(s, d);
    else if (a == NATIVE) s->wish = 0x0d00 | (s->mode == 2 ? 3 : 2);  // the other side's hold was changed, so noise control is up to us
}
// Taking a bud out pauses; putting one back within 5 min plays again, unless something was pressed or played meanwhile (sound goes on for some 7 s after a pause).
static void ears(State *s, uint32_t in) {
    volatile uint32_t *p = (uint32_t *)L.player; uint32_t was = s->worn, t = now();  // stub.s: 7 playing, 8 what the last press asked for, 9 when
    s->worn = in + 1; if (!was || was == in + 1) return;
    if (in + 1 < was) {
        if ((t - p[9] < 3 * S ? p[8] : p[7]) == 1) { s->paused = 1; s->removed = t; p[7] = p[8] = 2; p[9] = t; media(s, device(s), MR_PAUSE); }
    } else if (s->paused) {
        s->paused = 0; if (t - s->removed < 300 * S && p[9] == s->removed && (int32_t)(p[3] - s->removed) < 12 * S) { p[7] = p[8] = 1; p[9] = t; media(s, device(s), MR_PLAY); }
    }
}
static void setting(State *s, uint32_t id, uint32_t v) { if (id == 0x0d) s->mode = v; else if (id == 0x1b) s->one = v; else if (id == 0x26) s->vol = v; }
static void received(uint16_t c, const uint8_t *b, uint16_t n) {
    State *s = L.s; if (!s->cid || c != s->cid || !b) return;
    Msg *m = &s->msg[s->count % 48]; m->len = n; s->at[s->count % 48] = now();
    for (int i = 0; i < 62; i++) ((volatile uint8_t *)m->b)[i] = i < n ? b[i] : 0;
    if (n > 11 && b[0] == 4 && b[4] == 0x1d && !b[5]) {  // name, model, maker, serial, firmware
        int f = 0, k = 0; for (int i = 11; i < n && f < 5; i++) { if (f == 4 && k < 23) s->fw[k++] = b[i]; if (!b[i]) f++; }
        s->fw[k < 24 ? k : 23] = 0;
        for (f = 0; f < 64 && 11 + f < n && b[11 + f]; f++) ((volatile char *)s->name)[f] = b[11 + f];
        if (f && f < 64 && 11 + f < n) { s->name[f] = 0; s->naming = 1; }
    }
    s->count++; if (s->stage == 3) s->stage = 4;
    if (s->stage == 6 && n >= 8 && b[0] == 4 && b[4] == 0x19 && !b[5] && b[6] >= 6 && b[6] <= 8) stem(s, b[6], b[7] != 1);
    if (n == 8 && b[0] == 4 && b[4] == 6 && !b[5]) ears(s, !b[6] + !b[7]);
    if (n >= 7 && b[0] == 4 && b[4] == 4 && !b[5] && n == 7 + 5 * b[6]) {
        uint32_t low = 0, c = 0;
        for (int i = 0; i < b[6]; i++) {
            const uint8_t *e = b + 7 + 5 * i; int k = e[0] == 8 ? 2 : e[0] == 2 ? 1 : e[0] == 4 || e[0] == 1 ? 0 : 3, ok = e[2] <= 100 && (e[3] == 1 || e[3] == 2);
            s->bud[k] = ok ? e[2] : 255; if (ok && k < 3 && e[3] == 1) c |= 1 << k; if (ok && k < 2 && e[2] && (!low || e[2] < low)) low = e[2];
        }
        s->charging = c; if (low) s->level = low;
    }
    if (n >= 8 && b[0] == 4 && b[4] == 9 && !b[5]) setting(s, b[6], b[7]);
    if (n >= 8 && b[0] == 4 && b[4] == 9 && !b[5] && b[6] == 6) { if (b[7] == 1 && !s->own) s->again = (s->ticks - 1) | 1; s->own = b[7] == 1; }  // ours now: ask for press reports again
    publish(s); step(s);
}
static int peer(State *s) {  // the one device we're sending audio to
    const uint8_t *t = *(const uint8_t *const *)L.table; unsigned n = *(const uint16_t *)L.count; int found = 0;
    if (!t || !n || n > 256) return 0;
    for (; n--; t += 0x90) {
        if (!*(const uint32_t *)t) continue;
        uint32_t psm = *(const uint16_t *)(t + 6);
        if (psm == 0x1001) return 0;
        if (psm != 0x19 || t[0x35] || (t[0x34] != 4 && t[0x34] != 5)) continue;
        int same = found; for (int i = 0; i < 6; i++) { if (found && s->peer[i] != t[0x2e + i]) same = 0; }
        if (found && !same) return 0;
        for (int i = 0; i < 6; i++) ((volatile uint8_t *)s->peer)[i] = t[0x2e + i];
        found = 1;
    }
    return found;
}
static int put(State *s, const uint8_t *b, uint32_t n, uint32_t stage) { s->busy = 1; s->stage = stage; return ((Write)L.write)(sent, s->cid, 0, b, n); }
static int tell_pods(State *s, uint32_t id, uint32_t v, uint32_t stage) {
    static const uint8_t c[6] = { 4,0,4,0,9,0 }; for (int i = 0; i < 6; i++) ((volatile uint8_t *)s->cmd)[i] = c[i];
    s->cmd[6] = id; s->cmd[7] = v; return put(s, s->cmd, 11, stage);
}
// Asks for presses to be reported instead of handled by the AirPods: double (2), triple (4) and, if it has another job, hold (8).
static int gestures(State *s) { return tell_pods(s, 0x39, s->keys >> 8 == (NATIVE << 4 | NATIVE) ? 6 : 14, 6); }
static void step(State *s) {
    if (s->busy) return;
    int r = 0;
    if (!s->want) {
        if (s->stage == 6) r = tell_pods(s, 0x39, 0, 8);  // leave the AirPods as we found them
        else if (s->cid && s->stage >= 2) { uint16_t c = s->cid; s->cid = 0; s->stage = 0; level(s, 0); ((Close)L.close)(c); }
    } else if (s->stage == 9) {  // refused five times (not AirPods?): try again now and then, or at once for another device
        uint8_t was[6]; if (s->ticks & 255) return;
        for (int i = 0; i < 6; i++) ((volatile uint8_t *)was)[i] = s->peer[i];
        if (!peer(s)) return;
        int same = 1; for (int i = 0; i < 6; i++) if (was[i] != s->peer[i]) same = 0;
        if (!same) { s->fails = 0; s->wait = s->ticks; s->stage = 0; } else if ((int32_t)(s->ticks - s->wait) >= 0) { s->fails = 4; s->stage = 0; }
    } else if (s->stage == 0) {
        if ((int32_t)(s->ticks - s->wait) < 0 || !peer(s)) return;
        s->policy[0] = 0x00040003; s->policy[1] = 0x1001; s->stage = 1;
        r = ((Connect)L.connect)(ready, closed, received, 0x1001, s->peer, 0, &s->cid, s->policy);
    } else if (s->stage == 2) r = put(s, hello, 16, 3);
    else if (s->stage == 4) r = put(s, features, 14, 7);
    else if (s->stage == 7) { r = put(s, subscribe, 10, 5); s->again = (s->ticks + SETTLE) | 1; }
    else if (s->stage == 6 && s->wish) {
        uint32_t w = s->wish; s->wish = 0; r = tell_pods(s, w >> 8, w & 255, 6);
        if (!r && w >> 8 != 0x0d) { setting(s, w >> 8, w & 255); publish(s); }  // the AirPods confirm only the noise mode
    } else if (s->stage == 6 && s->claim) { s->claim = 0; if (!s->own) r = tell_pods(s, 6, 1, 6); }  // with several devices connected, they report presses only to the one that owns them
    else if (s->stage == 6 && s->again && (int32_t)(s->ticks - s->again) >= 0) { s->again = 0; r = gestures(s); }  // 2 s on, in case it was lost in their first burst of reports
    else if (s->stage == 5) { r = gestures(s); if (!r) { s->fails = 0; publish(s); } }
    if (r) { uint16_t c = s->cid; int st = s->stage; lost(s, r); if (c && st > 1) ((Close)L.close)(c); }
}
__attribute__((used)) void tick(void) {
    State *s = L.s; uint32_t t = now() | 1; s->ticks++;
    if (!s->sound || t - s->sound > S) s->claim = 1;  // playback starts here; never while it goes on, so another device can take over
    s->sound = t; step(s);
}
static void open(State *s) {
    uint32_t g[4]; ((void *(*)(void *))L.lock)(g);
    if (s->stage == 0) s->wait = s->ticks;
    step(s); ((void *(*)(void *))L.unlock)(g);
}
static void start(void *x) { State *s = x; s->starting = 0; if (!s->fails) open(s); }
static void wished(void *block, int token) {  // from Settings
    State *s = L.s; uint64_t v = 0; ((int (*)(int, uint64_t *))L.n_get)(token, &v);
    if (v >> 16 == 1) { s->keys = v & 0xffff; s->again = (s->ticks - 1) | 1; }
    uint32_t w = (uint32_t)v, id = w >> 8, x = w & 255; if (x && x <= (id == 0x0d ? 4 : id == 0x1b || id == 0x26 ? 2 : 0)) s->wish = w;
    open(s);
}
static void enlist(void *x) {
    State *s = x; volatile uint32_t *b = s->block;  // a block without captures, made by hand
    b[0] = L.global_block; b[1] = 1 << 28; b[2] = 0; b[3] = (uint32_t)wished; b[4] = (uint32_t)s->desc; ((volatile uint32_t *)s->desc)[1] = 20;
    int bad = ((int (*)(const char *, int *))L.n_check)(n_status, &s->status) | ((int (*)(const char *, int *, void *, void *))L.n_register)(n_wish, &s->set, ((void *(*)(long, unsigned long))L.global_queue)(0, 0), s->block);
    s->known = bad ? 3 : 2; publish(s);
}
// iOS is about to tell headphones the playback state: they have just connected, or it changed. The lock isn't held.
__attribute__((used)) void connected(void) {
    State *s = L.s; void *q = ((void *(*)(long, unsigned long))L.global_queue)(0, 0);
    if (!s->known) { s->known = 1; ((void (*)(void *, void *, void (*)(void *)))L.async_f)(q, s, enlist); }
    if (s->want && s->stage == 0 && !s->fails && !s->starting) {  // a moment later, when iOS is done connecting
        s->starting = 1; ((void (*)(uint64_t, void *, void *, void (*)(void *)))L.after_f)(((uint64_t (*)(uint64_t, int64_t))L.time)(0, 1500000000), q, s, start);
    }
}
__attribute__((naked, used, visibility("default"))) void heard(void) {  // in place of the lock routine, which it then calls
    __asm__("push {r0-r4, lr}\n bl _connected\n movw r12, :lower16:(_links+4+%c0-(1f+4))\n movt r12, :upper16:(_links+4+%c0-(1f+4))\n1: add r12, pc\n ldr.w r12, [r12]\n pop.w {r0-r4, lr}\n bx r12\n" :: "i"(__builtin_offsetof(Links, lock)));
}
__attribute__((naked, used, visibility("default"))) void entry(void) {  // in place of the media send routine, which it then calls
    __asm__("push {r0-r4, lr}\n bl _tick\n movw r12, :lower16:(_links+20-(1f+4))\n movt r12, :upper16:(_links+20-(1f+4))\n1: add r12, pc\n ldr.w r12, [r12]\n pop.w {r0-r4, lr}\n bx r12\n");
}
