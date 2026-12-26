"""Prints a readable timeline of an iOS Bluetooth packet log (.pklg). pklg.py FILE [all]   Addresses and keys are never printed."""
import struct, sys, time, re
d = open(sys.argv[1], 'rb').read(); every = 'all' in sys.argv[2:]
EV = {3:'Connection complete',5:'Disconnection complete',6:'Authentication complete',8:'Encryption change',0x12:'Role change',0x14:'Mode change',0x2c:'SCO connection complete',0x38:'Supervision timeout changed',0x10:'HARDWARE ERROR',0x1a:'Data buffer overflow',0x30:'Encryption key refresh',0x11:'Flush'}
WHY = {5:'authentication failure',6:'key missing',8:'connection timeout (signal lost or peer vanished)',0x13:'ended by the AirPods/remote user',0x14:'remote low resources',0x15:'remote powering off',0x16:'ended by the iPod',0x1f:'unspecified',0x22:'LMP response timeout',0x3b:'unacceptable parameters',0x3d:'MIC failure'}
SIG = {1:'reject',2:'connect request',3:'connect response',4:'config request',5:'config response',6:'disconnect request',7:'disconnect response',8:'echo request',10:'info request'}
PSM = {1:'SDP',3:'RFCOMM',0x17:'AVCTP',0x19:'AVDTP',0x1b:'AVCTP browse',0x1001:'Apple AACP'}
AV = {1:'discover',2:'get capabilities',3:'set configuration',4:'get configuration',5:'reconfigure',6:'open',7:'start',8:'close',9:'SUSPEND',10:'abort',12:'get all capabilities',13:'delay report'}
OPS = {0x44:'play',0x45:'stop',0x46:'PAUSE',0x4b:'forward',0x4c:'back'}
chan, frag, media = {}, {}, [0, None, None]; t0 = None; p = 0; big = None
def say(t, w, s):
    if media[0]: print(f'{media[1]}  iPod>  {media[0]} audio packets until {media[2]}'); media[0] = 0
    print(t, w, s)
def l2(t, out, h, b):
    if len(b) < 4: return
    n, cid = struct.unpack('<HH', b[:4]); b = b[4:4+n]; w = 'iPod> ' if out else 'AirP> '
    if cid == 1:
        while len(b) >= 4:
            c, i, m = b[0], b[1], struct.unpack('<H', b[2:4])[0]; q = b[4:4+m]; b = b[4+m:]; x = ''
            if c == 2: psm, s = struct.unpack('<HH', q[:4]); chan[(h, out, s)] = psm; x = PSM.get(psm, hex(psm)); 
            elif c == 3:
                dc, sc, r, _ = struct.unpack('<4H', q[:8]); psm = chan.get((h, not out, sc)); 
                if psm: chan[(h, out, dc)] = psm
                x = f'{PSM.get(psm, psm)} result {r}'
            elif c == 6: dc, sc = struct.unpack('<HH', q[:4]); x = PSM.get(chan.get((h, out, sc)), '?')
            if c in (1, 2, 3, 6) or every: say(t, w, f'L2CAP {SIG.get(c, c)} {x}')
        return
    psm = chan.get((h, not out, cid))
    if psm == 0x19:
        if len(b) > 12 and b[0] == 0x80 and b[1] in (0x60, 0xe0):
            ts = struct.unpack('>I', b[4:8])[0]
            if every: print(t, w, f'audio seq {struct.unpack(">H", b[2:4])[0]} ts {ts} len {len(b)}')
            if not media[0]: media[1] = t; print(t, w, f'audio starts: seq {struct.unpack(">H", b[2:4])[0]} ts {ts} first bytes {b[12:18].hex()} len {len(b)}')
            media[0] += 1; media[2] = t; return
        if len(b) >= 2: say(t, w, f'AVDTP {("cmd", "gen-reject", "accept", "REJECT")[b[0]&3]} {AV.get(b[1]&63, b[1]&63)} {b[2:].hex()}')
    elif psm == 0x17 and len(b) > 3:
        x = b[3:]; o = ''
        if len(x) > 4 and x[2] == 0x7c: o = f'button {OPS.get(x[3]&0x7f, hex(x[3]&0x7f))} {"up" if x[3]&0x80 else "down"}'
        say(t, w, f'AVRCP {o or x[:40].hex()}')
    elif psm == 3:
        m = re.findall(rb'[\x20-\x7e\r\n]{4,}', b); 
        if m: say(t, w, 'RFCOMM ' + ' '.join(repr(z.decode()) for z in m))
        elif every or b[1] & 0xef in (0x43, 0x2f, 0x0f, 0x63): say(t, w, f'RFCOMM ctl {b.hex()[:24]}')
    elif psm != 1 or every: say(t, w, f'{PSM.get(psm, "cid %#x" % cid)} {b[:48].hex()}')
while p + 13 <= len(d):
    n = struct.unpack('>I', d[p:p+4])[0]
    if big is None: big = n < 0x10000
    n, s, us = struct.unpack('>III' if big else '<III', d[p:p+12]); k = d[p+12]; b = d[p+13:p+4+n]; p += 4 + n
    t = time.strftime('%H:%M:%S', time.gmtime(s)) + f'.{us//1000:03d}'
    if k == 1 and b:
        e = b[0]
        if e in EV:
            st = b[2] if len(b) > 2 else 0; x = f'status {st:#x}'
            if e == 5: x = f'handle {struct.unpack("<H", b[3:5])[0]:#x}: {b[5]:#x} {WHY.get(b[5], "")}'
            say(t, 'radio ', f'{EV[e]} {x}')
        elif e == 0xf and len(b) > 5 and b[2]: say(t, 'radio ', f'command {struct.unpack("<H", b[4:6])[0]:#06x} failed {b[2]:#x}')
        elif e == 0xff and every: say(t, 'radio ', 'vendor ' + b[2:34].hex())
    elif k == 0 and len(b) >= 3:
        o = struct.unpack('<H', b[:2])[0]
        if o == 0x0406: say(t, 'iPod> ', f'asks the radio to DISCONNECT, reason {b[5]:#x}')
        elif every and o not in (0x040b,): say(t, 'iPod> ', f'command {o:#06x}')
    elif k in (2, 3) and len(b) >= 4:
        h, m = struct.unpack('<HH', b[:4]); pb = (h >> 12) & 3; h &= 0xfff; out = k == 2; key = (h, out)
        if pb == 1: frag[key] = frag.get(key, b'') + b[4:]
        else: frag[key] = b[4:]
        f = frag[key]
        if len(f) >= 4 and len(f) >= struct.unpack('<H', f[:2])[0] + 4: frag.pop(key); l2(t, out, h, f)
if media[0]: print(f'{media[1]}  iPod>  {media[0]} audio packets until {media[2]}')
