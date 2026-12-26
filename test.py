"""Runs the injected code in an ARM emulator on the iPod's own BTServer. test.py BTSERVER (needs unicorn)"""
import struct, sys
from unicorn import *
from unicorn.arm_const import *
bt = open(sys.argv[1], 'rb').read(); stub = bytearray(open('build/stub.bin', 'rb').read()); bls = [bytes.fromhex(l) for l in open('build/bl.txt').read().split()]
SL = 0x1d000; CAVE, STATE, SEND, CLOCK = 0x53c0, 0x1c7ce0, 0x266a4, 0x1afb80; STACK, H, PAY = 0x700000, 0x600000, 0x601000
EVENT = 0x11a958; stub[-24:] = struct.pack('<6I', CLOCK + SL, STATE + SL, (SEND + SL) | 1, (0xdf67c + SL) | 1, (EVENT + SL) | 1, 0)
def fresh():
    u = Uc(UC_ARCH_ARM, UC_MODE_THUMB); u.mem_map(0x4000 + SL, 0x1c4000); u.mem_write(0x4000 + SL, bt[:0x1ac000]); u.mem_map(H, 0x2000); u.mem_map(STACK - 0x4000, 0x4000)
    assert bt[CAVE-0x4000:CAVE-0x4000+len(stub)] == bytes(len(stub)); u.mem_write(CAVE + SL, bytes(stub))
    u.mem_write(0xb2d2c + SL, bls[0]); u.mem_write(0xb2dfc + SL, bls[1]); u.mem_write(0x116b5c + SL, bls[2]); u.mem_write(0x115b56 + SL, bls[3]); u.mem_write(0xb2ab6 + SL, bls[4]); u.sent = []; u.t = 0
    def hook(u, a, n, _):
        if a == CLOCK + SL:
            u.reg_write(UC_ARM_REG_R0, u.t & 0xffffffff); u.reg_write(UC_ARM_REG_R1, u.t >> 32)
            for r in (UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_R12): u.reg_write(r, 0xdeadbeef)
            lr = u.reg_read(UC_ARM_REG_LR); assert lr & 1; u.reg_write(UC_ARM_REG_PC, lr)
        elif a == SEND + SL:
            u.sent.append((u.reg_read(UC_ARM_REG_R0), u.reg_read(UC_ARM_REG_R1), bytes(u.mem_read(H, 0x20)))); u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))
    u.hook_add(UC_HOOK_CODE, hook, begin=CLOCK + SL, end=CLOCK + SL + 3); u.hook_add(UC_HOOK_CODE, hook, begin=SEND + SL, end=SEND + SL + 1)
    return u
KEEP = [UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6, UC_ARM_REG_R7, UC_ARM_REG_R8, UC_ARM_REG_R9, UC_ARM_REG_R10, UC_ARM_REG_R11]
def send(u, sec, seq, pay=b'\x47\xfc\x00\x00\xb0', h12=0, v=0x80, site=0xb2d2c, retry=False):
    u.t = int(sec * 24e6)
    if not retry: u.mem_write(H, struct.pack('>BBHII', v, 0x60, seq & 0xffff, int(sec * 1000) & 0xffffffff, 0) + bytes([h12]) + b'\0' * 11 + struct.pack('<II', len(pay), PAY)); u.mem_write(PAY, pay or b'\0')
    for i, r in enumerate(KEEP): u.reg_write(r, 0x1000 + i)
    u.reg_write(UC_ARM_REG_SP, STACK - 0x100); u.reg_write(UC_ARM_REG_R0, 7); u.reg_write(UC_ARM_REG_R1, H); n = len(u.sent)
    u.emu_start((site + SL) | 1, site + SL + 4, count=300)
    assert u.reg_read(UC_ARM_REG_PC) == site + SL + 4 and len(u.sent) == n + 1, 'did not return'
    assert [u.reg_read(r) for r in KEEP] == [0x1000 + i for i in range(8)] and u.reg_read(UC_ARM_REG_SP) == STACK - 0x100, 'registers'
    a, b, h = u.sent[-1]; assert (a, b) == (7, H) and h[:4] == struct.pack('>BBH', v, 0x60, seq & 0xffff) and h[8:12] == b'\0' * 4
    return struct.unpack('>I', h[4:8])[0]
F = 1024 / 44100
u = fresh(); T = 5000.0  # beyond 32 bits of ticks
ts = [send(u, T + i * F, 65530 + i) for i in range(400)]
assert all(b - a == 1024 for a, b in zip(ts, ts[1:])); print('AAC: 1024 a packet, across sequence wrap')
last = ts[-1]; t = T + 399 * F
assert send(u, t + .01, 65530 + 399, site=0xb2dfc, retry=True) == last; print('retry keeps its timestamp, second call site')
for gap in (.15, 2.07, 60, 900, 7200):
    t += gap; s = 1000 + int(gap); n = send(u, t, s); err = (n - last) % 2**32 - gap * 44100; assert abs(err) < max(8, gap * 44100 * 2e-5), (gap, err)
    assert (send(u, t + F, s + 1) - n) % 2**32 == 1024; last = (n + 1024) % 2**32; t += F; print(f'pause of {gap} s: follows real time (off by {err:.0f} samples)')
b = [send(u, t + .02 + i * .001, 3000 + i) for i in range(5)]; assert all(y - x == 1024 for x, y in zip(b, b[1:])); print('burst: still 1024 a packet')
u = fresh(); sbc = bytes([0x9c, 0xbd, 53, 0]); r = [send(u, T + i * .02, i, sbc, h12=7) for i in range(4)]; assert [y - x for x, y in zip(r, r[1:])] == [896] * 3; print('SBC 7 frames x 16 x 8 = 896')
u = fresh(); assert send(u, T, 1, v=0) == int(T * 1000); print('not an audio packet: untouched')
u = fresh(); send(u, T, 1, pay=b''); send(u, T + F, 2, pay=b''); print('empty packet: safe')
def heard(u, state):  # up to the replaced call's real target, as iOS runs it
    u.reg_write(UC_ARM_REG_R0, 0x1234); u.reg_write(UC_ARM_REG_R6, state); u.reg_write(UC_ARM_REG_SP, STACK - 0x100)
    u.emu_start((0x116b5c + SL) | 1, 0xdf67c + SL, count=50)
    assert u.reg_read(UC_ARM_REG_PC) == 0xdf67c + SL and u.reg_read(UC_ARM_REG_LR) == (0x116b60 + SL) | 1 and u.reg_read(UC_ARM_REG_R0) == 0x1234 and u.reg_read(UC_ARM_REG_R6) == state
def event(u, e):      # up to the replaced call's real target, with its arguments
    for r, v in ((UC_ARM_REG_R0, 0x11), (UC_ARM_REG_R1, 0x33), (UC_ARM_REG_R2, e), (UC_ARM_REG_SP, STACK - 0x100)): u.reg_write(r, v)
    u.emu_start((0x115b56 + SL) | 1, EVENT + SL, count=50)
    assert [u.reg_read(r) for r in (UC_ARM_REG_PC, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_SP)] == [EVENT + SL, (0x115b5a + SL) | 1, 0x11, 0x33, e, STACK - 0x100]
u = fresh()
for s in (0, 1, 2): heard(u, s); assert struct.unpack('<I', u.mem_read(STATE + SL + 28, 4))[0] == s
for e in range(501, 513): event(u, e)
print('playback state is noted; button events reach our routine unchanged (its choices: probe selftest)')
for there in (0, 1):   # name to the audio system, with and without our routine
    u.mem_write(CAVE + SL + len(stub) - 4, struct.pack('<I', (H + 0x400) | 1 if there else 0)); u.mem_write(H + 0x400, bytes.fromhex('0a22 0b23 0021 7047'.replace(' ', ''))); seen = []   # movs r2, r3, r1; bx lr
    k = u.hook_add(UC_HOOK_CODE, lambda u, a, n, _: seen.append(u.reg_read(UC_ARM_REG_R0)), begin=H + 0x400, end=H + 0x401)
    for r, v in ((UC_ARM_REG_R5, 0x55), (UC_ARM_REG_R0, 0x55), (UC_ARM_REG_R8, PAY), (UC_ARM_REG_R11, (H + 0x500) | 1), (UC_ARM_REG_SP, STACK - 0x100)): u.reg_write(r, v)
    u.emu_start((0xb2ab6 + SL) | 1, H + 0x500, count=50); u.hook_del(k)
    assert seen == [PAY] * there and [u.reg_read(r) for r in (UC_ARM_REG_PC, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_SP)] == [H + 0x500, (0xb2aba + SL) | 1, 0x55, PAY, STACK - 0x100]
print('the name passes through our routine to the audio system')
print('ALL PASSED')
