// probe selftest | show     Tests aap.c in this process against stand-ins; prints the reports the running copy has received.
#define main podfix_main
#include "../podfix.c"
#undef main
// ---- self-test: the same code in this process, against stand-ins
static struct { void (*ready)(uint16_t, uint16_t, uint16_t, int); void (*closed)(uint16_t, int); void (*rx)(uint16_t, const uint8_t *, uint16_t); void (*sent)(uint16_t, const uint8_t *, uint16_t, int); uint32_t psm, n; const uint8_t *data; uint8_t to[6]; int conn, wr, cl, next, ev, dev, set, none, note; uint32_t e, lvl; void (*job)(void *); void *arg; } M;
static void *mq(long a, unsigned long b) { return (void *)0x44; }
static void ma(void *q, void *x, void (*f)(void *)) { if (q == (void *)0x44) { M.job = f; M.arg = x; } }
static void ms(void *d, uint32_t v) { if (d == (void *)0x33) { M.set++; M.lvl = v; } }
static void m0(void *d) { if (d == (void *)0x33) { M.none++; M.lvl = 0; } }
static void *mb(void) { return (void *)0x55; }
static void mt(void *m, void *d) { if (m == (void *)0x55 && d == (void *)0x33) M.note++; }
static int run(void) { if (!M.job) return 0; void (*f)(void *) = M.job; M.job = 0; f(M.arg); return 1; }
static void *mm(void) { return (void *)0x11; }
static void *md(void) { return (void *)0x22; }
static void *mf(void *m, const uint8_t *a, int x) { return m == (void *)0x22 && x == 1 && !memcmp(a, "\1\2\3\4\5\6", 6) && !M.dev ? (void *)0x33 : 0; }
static void me(void *m, void *d, uint32_t e) { if (m == (void *)0x11 && d == (void *)0x33) { M.ev++; M.e = e; } }
static int mc(void *a, void *b, void *c, uint32_t psm, const uint8_t *p, const void *z, uint16_t *cid, const uint32_t *pol) { M.ready = a; M.closed = b; M.rx = c; M.psm = psm; memcpy(M.to, p, 6); *cid = 0x45; M.conn++; return z != 0 || pol[0] != 0x40003 || pol[1] != 0x1001; }
static int mw(void *a, uint32_t c, void *x, const uint8_t *d, uint32_t n) { M.sent = a; M.data = d; M.n = n; M.wr++; return c != 0x45 || x != 0; }
static int mx(uint32_t c) { M.cl++; return c != 0x45; }
static int mn(int a, int b) { M.next++; return a * 1000 + b; }
static struct { int lk, reg, posts; uint64_t set, got; void *late, *lctx; void (*wish)(void *, int); uint64_t when; } W;
static void *mlk(void *g) { W.lk++; return g; }
static void *mul(void *g) { W.lk--; return g; }
static void maf(uint64_t w, void *q, void *x, void (*f)(void *)) { W.when = w; W.late = f; W.lctx = x; }
static uint64_t mtm(uint64_t b, int64_t d) { return d; }
static uint32_t mreg(const char *n, int *t, void *q, void *b) { uint32_t *k = b; *t = 7; W.reg += !strcmp(n, "io.github.hann8n.podfix.set") && q == (void *)0x44 && k[0] == 0x99 && k[1] == 1 << 28 && ((uint32_t *)k[4])[1] == 20; W.wish = (void *)k[3]; return 0; }
static uint32_t mchk(const char *n, int *t) { *t = 8; W.reg += !strcmp(n, "io.github.hann8n.podfix.status"); return 0; }
static uint32_t mget(int t, uint64_t *v) { *v = t == 7 ? W.got : 99; return 0; }
static uint32_t mset(int t, uint64_t v) { if (t == 8) W.set = v; return 0; }
static uint32_t mpost(const char *n) { W.posts += !strcmp(n, "io.github.hann8n.podfix.status"); return 0; }
static struct { int made, freed, set, said; char is[64]; } N;
static void nnew(char *o, const char *s, uint32_t n, int utf8) { N.made += utf8 == 1; *(const char **)o = strndup(s, n); }
static void nfree(char *o) { N.freed++; free(*(char **)o); }
static void nget(char *o, void *d) { if (d == (void *)0x33) nnew(o, N.is, strlen(N.is), 1); }
static int ndiff(char **a, char **b) { return !!strcmp(*a, *b); }
static void nstamp(uint32_t *o) { o[0] = 77; o[1] = 0xabcd0000 | 500; }
static void nset(void *d, char **s, int64_t *t) { if (d == (void *)0x33 && t[0] == 77 && t[1] == 500) { N.set++; strcpy(N.is, *s); } }
static void nsay(void *x, void *d) { if (!x && d == (void *)0x33) N.said++; }
static struct { int n, c, no; } C;
static int msend(int c, void *x) { if (C.no) return 0; C.n += !x; C.c = c; return 1; }
static void *mdo(const char *p, int f) { return strstr(p, "/MediaRemote") && f == 1 ? (void *)0x77 : 0; }
static void *mds(void *h, const char *n) { return h == (void *)0x77 && !strcmp(n, "MRMediaRemoteSendCommand") ? (void *)msend : 0; }
static uint64_t clk; static uint32_t pl[19]; static uint64_t mclk(void) { return clk << 10; }
#define T(x) do { if (!(x)) { printf("FAILED: %s\n", #x); return 1; } } while (0)
// Stand-in AirPods and music app: a press sends "pause" or "play" by the last report from iOS, which comes 1.1 s after the music changed.
// Gaps between presses in tenths of a second: as recorded from AirPods 4 on 2026-12-26, then quicker. Returns the presses that did nothing.
static int presses(void (*pr)(void *, void *, uint32_t)) {
    static const uint8_t gap[] = { 20, 20, 13, 120, 12, 30, 7, 9, 6, 10, 8, 7, 11, 6, 6 };
    int app = 1, was = 1, told = 1, left = 0, dead = 0; pl[7] = 1; pl[3] = clk;
    for (int i = 0; i < (int)sizeof gap; i++) {
        int n = C.n, e = M.ev, old = app; pr((void *)0x11, (void *)0x33, told ? 502 : 501); run();
        if (C.n > n) app = C.c == 2 ? !app : C.c == 0; else if (M.ev > e) app = M.e == 501;
        dead += app == old;
        for (int t = 0; t < gap[i]; t++) { clk += 2344; if (app) pl[3] = clk; if (app != was) { was = app; left = 11; } else if (left && !--left) told = app, pl[7] = app ? 1 : 2; }
    }
    return dead;
}
static int selftest(void) {
    static uint8_t tab[3 * 0x90]; const uint8_t *tp = tab; uint16_t cnt = 3;
    uint32_t a = load(mach_task_self(), (Links){ 0, (uint32_t)mc, (uint32_t)mw, (uint32_t)mx, (uint32_t)mn, (uint32_t)&tp, (uint32_t)&cnt, (uint32_t)mm, (uint32_t)me, (uint32_t)md, (uint32_t)mf, (uint32_t)mq, (uint32_t)ma, (uint32_t)ms, (uint32_t)m0, (uint32_t)mb, (uint32_t)mt, (uint32_t)mclk, (uint32_t)pl, (uint32_t)mlk, (uint32_t)mul, (uint32_t)maf, (uint32_t)mtm, (uint32_t)mreg, (uint32_t)mchk, (uint32_t)mget, (uint32_t)mset, (uint32_t)mpost, 0x99, (uint32_t)nnew, (uint32_t)nfree, (uint32_t)nget, (uint32_t)ndiff, (uint32_t)nstamp, (uint32_t)nset, (uint32_t)nsay, (uint32_t)mdo, (uint32_t)mds }); T(a);
    int (*go)(int, int) = (void *)(a + ENTRY + 1); State *s = (State *)(a + CODE);
    T(go(4, 7) == 4007 && s->ticks == 1 && !M.conn);
    s->own = 1; s->want = 1; s->keys = KEYS_USUAL; T(go(1, 2) == 1002 && !M.conn);                  // no headphones: nothing happens
    for (int i = 0; i < 2; i++) { uint8_t *e = tab + i * 0x90; e[0] = 1; e[6] = 0x19; e[0x34] = 4; memcpy(e + 0x2e, "\1\2\3\4\5\6", 6); }
    tab[0x90 + 0x2e] = 9; go(1, 2); T(!M.conn);                     // two devices: nothing happens
    tab[0x90 + 0x2e] = 1; T(go(1, 2) == 1002 && M.conn == 1 && M.psm == 0x1001 && !memcmp(M.to, "\1\2\3\4\5\6", 6)); go(1, 2); T(M.conn == 1 && !M.wr);
    M.ready(0x45, 9, 9, 0); T(M.wr == 1 && M.n == 16 && !memcmp(M.data, "\0\0\4\0\1\0\2\0\0\0\0\0\0\0\0\0", 16)); go(1, 2); T(M.wr == 1);   // each answer brings the next step, sound or not
    M.sent(0x45, 0, 0, 0); go(1, 2); T(M.wr == 1);
    static uint8_t big[200]; big[0] = 1; M.rx(0x45, big, 200); T(s->count == 1 && s->msg[0].len == 200 && s->msg[0].b[0] == 1);
    T(M.wr == 2 && M.n == 14 && M.data[4] == 0x4d && M.data[6] == 0xd7); go(1, 2); T(M.wr == 2); M.sent(0x45, 0, 0, 0);
    T(M.wr == 3 && M.n == 10 && M.data[4] == 15); M.sent(0x45, 0, 0, 0);
    T(M.wr == 4 && M.n == 11 && !memcmp(M.data, "\4\0\4\0\x09\0\x39\x06\0\0\0", 11) && s->stage == 6); M.sent(0x45, 0, 0, 0); go(1, 2); T(M.wr == 4);
    for (int i = 0; i < 100; i++) go(1, 2); T(M.wr == 5 && M.data[6] == 0x39 && M.data[7] == 6 && s->stage == 6); M.sent(0x45, 0, 0, 0); go(1, 2); T(M.wr == 5);   // asks once more
    uint8_t st[8] = { 4,0,4,0,0x19,0,6,2 }; M.rx(0x45, st, 8); T(run() && C.n == 1 && C.c == 4); st[7] = 1; M.rx(0x45, st, 8); T(run() && C.n == 2 && C.c == 5); st[7] = 2; st[6] = 7; M.rx(0x45, st, 8); T(run() && C.n == 3 && C.c == 5 && s->presses == 3);
    st[6] = 5; M.rx(0x45, st, 8); st[6] = 9; M.rx(0x45, st, 8); st[6] = 6; M.rx(0x45, st, 7); M.rx(0x46, st, 8); T(!run()); M.dev = 1; M.rx(0x45, st, 8); T(!run() && !M.ev); M.dev = 0;
    C.no = 1; M.rx(0x45, st, 8); T(run() && M.ev == 1 && M.e == 505); C.no = 0; M.ev = C.n = 0; s->refused = 0;
    uint8_t er[8] = { 4,0,4,0,6,0,0,0 }; clk = 1000000; M.ev = 0;
#define EAR(x, y) (er[6] = x, er[7] = y, M.rx(0x45, er, 8), run(), clk += 23438)
    pl[7] = 1; EAR(0, 0); T(!C.n); EAR(0, 1); T(C.n == 1 && C.c == 1 && pl[8] == 2); EAR(0, 1); T(C.n == 1); EAR(0, 0); T(C.n == 2 && C.c == 0 && pl[8] == 1);   // out pauses, in plays
    clk += 100000; EAR(0, 1); T(C.n == 3); pl[7] = 2; clk += 301 * 23438; EAR(0, 0); T(C.n == 3);                       // put back too late
    EAR(0, 1); EAR(0, 0); T(C.n == 3);                                                                                // was paused already
    pl[7] = 1; EAR(0, 1); T(C.n == 4); pl[7] = 2; clk += 100000; EAR(1, 1); T(C.n == 4); EAR(0, 1); T(C.n == 5 && C.c == 0); EAR(0, 0); T(C.n == 5);   // both out, back in: plays once
    pl[7] = 1; EAR(0, 2); T(C.n == 6); pl[9]++; EAR(0, 0); T(C.n == 6);                                                // pressed meanwhile
    clk += 100000; pl[7] = 1; EAR(0, 1); T(C.n == 7); clk += 20 * 23438; pl[3] = clk; EAR(0, 0); T(C.n == 7);          // played from the screen meanwhile
    EAR(1, 0); clk += 100000; pl[7] = 1; EAR(1, 1); T(C.n == 8 && C.c == 1); EAR(1, 0); T(C.n == 9 && C.c == 0); EAR(0, 0); T(C.n == 9); T(!M.ev);   // using just one bud
    // single press: iOS switches between play and pause itself; other buttons go the usual way; if refused, the usual way with the best guess
    void (*pr)(void *, void *, uint32_t) = (void *)(a + PRESSED + 1); C.n = 0; clk += 100000; pl[3] = clk; pl[7] = 1; pl[10] = 0;
    pr((void *)0x11, (void *)0x33, 501); T(run() && C.n == 1 && C.c == 2 && !M.ev && pl[8] == 2 && pl[10] == 1 && !(pl[12] & 1)); clk += 5000; pr((void *)0x11, (void *)0x33, 501); T(run() && C.n == 2 && C.c == 2 && pl[8] == 1 && (pl[13] & 1));
    pr((void *)0x11, (void *)0x33, 505); T(M.ev == 1 && M.e == 505 && !run()); C.no = 1; clk += 100000; pr((void *)0x11, (void *)0x33, 501); T(run() && M.ev == 2 && M.e == 501); pr((void *)0x11, (void *)0x33, 501); T(run() && M.ev == 3 && M.e == 502 && s->refused == 2); C.no = 0;
    M.ev = 2;                                     // pressed meanwhile
    // "pause" from the AirPods is a press as well, twice in a row too; not from other headphones, just after a bud came out, or without the channel
    C.n = 0; clk += 100000; pl[3] = clk; pl[7] = 1; pr((void *)0x11, (void *)0x33, 502); T(run() && C.n == 1 && C.c == 2 && pl[8] == 2); clk += 9000; pr((void *)0x11, (void *)0x33, 502); T(run() && C.n == 2 && C.c == 2 && pl[8] == 1 && M.ev == 2);
    pr((void *)0x11, (void *)0x34, 502); T(!run()); s->removed = clk; pr((void *)0x11, (void *)0x33, 502); T(!run() && M.ev == 3 && M.e == 502); s->removed = clk - 100000; s->stage = 5; pr((void *)0x11, (void *)0x33, 502); T(!run() && M.ev == 4); M.ev = 2;
    clk += 100000; T(presses(pr) > 0); clk += 100000; s->stage = 6; T(presses(pr) == 0); clk += 100000; M.ev = 2;   // without the fix (no channel) some are lost, with it none
    uint8_t bt[22] = { 4,0,4,0,4,0,3, 2,1,90,2,1, 4,1,80,2,1, 8,1,0,4,1 }; M.rx(0x45, bt, 22); T(!M.set && run() && M.set == 1 && M.lvl == 80 && M.note == 1 && s->bud[0] == 80 && s->bud[1] == 90 && s->bud[2] == 255);
    M.rx(0x45, bt, 22); T(!run()); bt[14] = 79; M.rx(0x45, bt, 22); bt[14] = 78; M.rx(0x45, bt, 22); T(run() && M.set == 2 && M.lvl == 78 && !run());  // two changes, told once
    bt[15] = 4; M.rx(0x45, bt, 22); T(run() && M.lvl == 90 && s->bud[0] == 255); bt[10] = 4; M.rx(0x45, bt, 22); T(!run() && M.lvl == 90); bt[6] = 9; M.rx(0x45, bt, 22); M.rx(0x45, bt, 21); T(!run());
    // Settings: registers when iOS first speaks to the headphones, publishes what changed, passes a wish on
    void (*hd)(void) = (void *)(a + HEARD + 1); hd(); T(W.lk == 1); W.lk = 0; T(run() && W.reg == 2 && !W.late);
    T(run() && W.posts == 1 && (uint32_t)W.set == 0xffffff && (uint32_t)(W.set >> 32) == (1 | 4 << 8 | 5 << 16 | 6 << 24)); hd(); W.lk = 0; T(!run() && W.reg == 2);
    uint8_t nm[11] = { 4,0,4,0,9,0,0x0d,2 }; M.rx(0x45, nm, 11); T(run() && W.posts == 2 && (W.set >> 24 & 255) == 2); M.rx(0x45, nm, 11); T(!run());
    int w = M.wr; W.got = 0xd03; W.wish(0, 7); T(!W.lk && M.wr == w + 1 && M.n == 11 && !memcmp(M.data, "\4\0\4\0\x09\0\x0d\3\0\0\0", 11)); W.got = 0xd02; W.wish(0, 7); T(M.wr == w + 1); M.sent(0x45, 0, 0, 0); T(M.wr == w + 2 && M.data[7] == 2); M.sent(0x45, 0, 0, 0);
    static const uint16_t no[] = { 0xd05, 0xd00, 0x1b03, 0x3902, 2, 0 }; for (int i = 0; i < 6; i++) { W.got = no[i]; W.wish(0, 7); } T(M.wr == w + 2 && !W.lk && !run());
    nm[6] = 0x1b; M.rx(0x45, nm, 11); T(run() && (W.set >> 27 & 15) == 2); W.got = 0x1b01; W.wish(0, 7); T(M.wr == w + 3 && !memcmp(M.data, "\4\0\4\0\x09\0\x1b\1\0\0\0", 11) && run() && (W.set >> 24 & 255) == (2 | 1 << 3)); M.sent(0x45, 0, 0, 0);
    nm[6] = 0x26; nm[7] = 1; M.rx(0x45, nm, 11); T(run() && (W.set >> 24 & 255) == (2 | 1 << 3 | 1 << 5)); M.wr = 5;
    bt[6] = 3; bt[10] = 1; M.rx(0x45, bt, 22); T(run() && (W.set >> 33 & 7) == 2 && (W.set >> 8 & 255) == 90); bt[10] = 2; M.rx(0x45, bt, 22); T(run() && !(W.set >> 33 & 7)); bt[10] = 4;
    // the stem's jobs from Settings: hold is asked for only when it has another one
    w = M.wr; C.n = 0; W.got = 1 << 16 | NOTHING << 12 | NATIVE << 8 | TOGGLE << 4 | FORWARD; W.wish(0, 7); T(M.wr == w + 1 && M.data[6] == 0x39 && M.data[7] == 14); M.sent(0x45, 0, 0, 0);
    st[6] = 6; st[7] = 1; M.rx(0x45, st, 8); T(run() && C.n == 1 && C.c == 4); st[7] = 2; M.rx(0x45, st, 8); T(run() && C.n == 2 && C.c == 2); st[6] = 8; M.rx(0x45, st, 8); T(!run() && M.wr == w + 1);
    s->mode = 2; st[7] = 1; M.rx(0x45, st, 8); run(); T(M.wr == w + 2 && M.data[6] == 0x0d && M.data[7] == 3 && C.n == 2); M.sent(0x45, 0, 0, 0);
    W.got = 1 << 16 | KEYS_USUAL; W.wish(0, 7); T(M.wr == w + 3 && M.data[6] == 0x39 && M.data[7] == 6 && !W.lk); M.sent(0x45, 0, 0, 0); M.wr = 5;
    // another device owns the AirPods: claimed when sound starts, not while it goes on
    uint8_t ow[11] = { 4,0,4,0,9,0,6,0 }; w = M.wr; go(1, 2); M.rx(0x45, ow, 11); go(1, 2); go(1, 2); T(!s->own && M.wr == w); clk += 30000; go(1, 2); T(M.wr == w + 1 && !memcmp(M.data, "\4\0\4\0\x09\0\6\1\0\0\0", 11));
    M.sent(0x45, 0, 0, 0); go(1, 2); T(M.wr == w + 1); ow[7] = 1; M.rx(0x45, ow, 11); T(s->own && M.wr == w + 2 && M.data[6] == 0x39 && M.data[7] == 6); M.sent(0x45, 0, 0, 0); clk += 30000; go(1, 2); go(1, 2); T(M.wr == w + 2); M.wr = 5;
    // the name: set once, only when it differs; nothing without an end or too long
    uint8_t di[120] = { 4,0,4,0,0x1d }; strcpy(N.is, "Pods - Find My"); strcpy((char *)di + 11, "J’s Pods"); M.rx(0x45, di, 120); T(run() && N.set == 1 && N.said == 1 && !strcmp(N.is, "J’s Pods")); M.rx(0x45, di, 120); T(run() && N.set == 1 && N.made == 4 && N.freed == 4 && !run());
    memset(di + 11, 'x', 109); M.rx(0x45, di, 120); T(!run()); M.rx(0x45, di, 40); T(!run() && N.set == 1);
    uint32_t n = s->count; for (int i = 0; i < 100; i++) M.rx(0x45, big, 3); T(s->count == n + 100 && s->stage == 6);
    s->want = 0; go(1, 2); T(M.wr == 6 && M.data[6] == 0x39 && !M.data[7] && !M.cl); go(1, 2); T(!M.cl); M.sent(0x45, 0, 0, 0); go(1, 2); T(M.cl == 1 && s->stage == 0 && run() && M.none == 1 && !M.lvl); go(1, 2); T(M.cl == 1);
    s->want = 1; hd(); W.lk = 0; T(W.late && W.when == 1500000000 && M.conn == 1); ((void (*)(void *))W.late)(W.lctx); T(!W.lk && M.conn == 2); W.late = 0;      // opens by itself, without sound
    M.ready(0x45, 0, 0, 5); go(1, 2); T(s->stage == 0 && M.conn == 2); hd(); W.lk = 0; T(!W.late);     // refused: waits, then tries again
    for (int i = 0; i < 135; i++) go(1, 2); T(M.conn == 3); M.ready(0x45, 0, 0, 0); bt[6] = 3; bt[10] = 2; M.rx(0x45, bt, 22); T(run() && M.lvl); M.closed(0x45, 3); T(s->closes == 1 && !s->cid && run() && !M.lvl && !run());
    s->fails = 1; for (int i = 0; i < 2000; i++) { int k = M.conn; go(1, 2); if (M.conn != k) M.ready(0x45, 0, 0, 5); } T(s->stage == 9 && s->fails == 5);  // gives up
    w = M.conn; for (int i = 0; i < 14000; i++) { int k = M.conn; go(1, 2); if (M.conn != k) M.ready(0x45, 0, 0, 5); } T(s->stage == 9 && M.conn == w + 1);  // one more try after 5 minutes
    tab[0x2e] = tab[0x90 + 0x2e] = 7; for (int i = 0; i < 300; i++) go(1, 2); T(M.conn == w + 2 && M.to[0] == 7);   // other headphones: at once
    void (*nd)(uint8_t *) = (void *)(a + NAMED + 1); static char lg[64] = "Somebody’s AirPods - Find My"; uint8_t ls[12] = { 33 }, ss[3][12]; *(uint32_t *)(ls + 4) = strlen(lg); *(char **)(ls + 8) = lg; nd(ls); T(!strcmp(lg, "Somebody’s AirPods") && *(uint32_t *)(ls + 4) == strlen(lg) && ls[0] == 33); nd(ls); T(!strcmp(lg, "Somebody’s AirPods"));
    static const char *in[3] = { "P - Find My", " - Find My", "P-Find My" }; for (int i = 0; i < 3; i++) { ss[i][0] = strlen(in[i]) << 1; memcpy(ss[i] + 1, in[i], strlen(in[i])); nd(ss[i]); } T(ss[0][0] == 2 && ss[0][1] == 'P' && !ss[0][2] && ss[1][0] == 20 && ss[1][1] == ' ' && ss[2][0] == 18);
    puts("selftest passed"); return 0;
}
static char who(const uint8_t *a) {  // a letter for each address, so none is shown
    static uint8_t k[8][6]; static int n; int i = 0; while (i < n && memcmp(k[i], a, 6)) i++;
    if (i == n) { if (n == 8) return '?'; memcpy(k[n++], a, 6); } return 'A' + i;
}
static void show(const State *s) {
    uint32_t t = (uint32_t)(mach_absolute_time() >> 10);
    static const char *N[] = { "idle", "connecting", "open", "hello sent", "answered", "subscribed", "ready", "features sent", "closing", "gave up" };
    printf("channel: %s, result %u, closed %u times, %u reports, %u presses passed on \n", N[s->stage % 10], s->result, s->closes, s->count, s->presses);
    for (uint32_t i = s->count > 48 ? s->count - 48 : 0; i < s->count; i++) {
        const Msg *m = &s->msg[i % 48]; const uint8_t *b = m->b; int op = m->len > 5 && b[0] == 4 ? b[4] | b[5] << 8 : -1;
        printf("%3u  %6.1f s ago  %3u bytes  ", i, (t - s->at[i % 48]) / 23437.5, m->len);
        if (op == 4) for (int k = 0; k < b[6] && 7 + 5 * k + 4 < 62; k++) { const uint8_t *e = b + 7 + 5 * k; printf("%s %u%%%s  ", e[0] == 4 ? "left" : e[0] == 2 ? "right" : e[0] == 8 ? "case" : "single", e[2], e[3] == 1 ? " charging" : e[3] == 4 ? " (away)" : ""); }
        else if (op == 6) printf("ears: %u %u (0 in ear, 1 out, 2 in case)", b[6], b[7]);
        else if (op == 9) printf("setting %#04x = %u %u", b[6], b[7], b[8]);
        else if (op == 0x19) printf("stem press: %s, %s", b[6] == 5 ? "single" : b[6] == 6 ? "double" : b[6] == 7 ? "triple" : "long", b[7] == 1 ? "left" : "right");
        else if (op == 0x1d) printf("device information, name \"%.40s\" (rest not shown: serial numbers)", (const char *)b + 11);
        else if (op == 0x0e) printf("sound from device %c, kind %u", who(b + 6), b[12]);
        else if (op == 0x2e) { printf("connected:"); for (int k = 9; k + 8 <= m->len && k + 8 <= 62; k += 8) printf(" device %c (%u %u)", who(b + k), b[k + 6], b[k + 7]); printf("  [head %u %u %u]", b[6], b[7], b[8]); }
        else if (op < 0) printf("hello answer");
        else printf("type %#04x", op);
        puts("");
    }
}
int main(int c, char **v) {
    const char *m = c > 1 ? v[1] : ""; if (!strcmp(m, "selftest")) return selftest();
    pid_t p = find(); task_t t; uint32_t sl, a; static State s; if (!p || task_for_pid(mach_task_self(), p, &t) || !slide(t, &sl)) { puts("no BTServer"); return 1; }
    if (!(a = channel_state(t, sl)) || !rd(t, a, &s, sizeof s)) { puts("not loaded"); return 1; }
    if (!strcmp(m, "send") && c == 4) {  // try a setting on the open channel; goes out with the next audio packet
        uint32_t at = a + __builtin_offsetof(State, wish), w = strtoul(v[2], 0, 16) << 8 | strtoul(v[3], 0, 16); if (s.stage != 6) { puts("not ready"); return 1; }
        vm_write(t, at, (vm_offset_t)&w, 4); for (int i = 0; i < 40 && w; i++) { usleep(50000); rd(t, at, &w, 4); } puts(w ? "not sent (no sound playing?)" : "sent"); return 0;
    }
    show(&s); return 0;
}
