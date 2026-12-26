#!/bin/sh
# Turns aap.c into build/aap/blob.h. Called by ../build.sh.
set -e
cd "$(dirname "$0")/.."; O=build/aap; rm -rf $O; mkdir -p $O; K="$(xcrun --sdk iphoneos --show-sdk-path)"
xcrun clang -target armv7-apple-ios9.0 -isysroot "$K" -mthumb -Os -Wall -ffreestanding -fno-stack-protector -fvisibility=hidden -c aap/aap.c -o $O/aap.o
printf -- '--- !tapi-tbd-v3\narchs: [ armv7 ]\nplatform: ios\ninstall-name: /usr/lib/libSystem.B.dylib\nexports: []\n...\n' > $O/libSystem.tbd  # only to satisfy the linker
xcrun ld -arch armv7 -platform_version ios 9.0 9.3 -dylib -undefined dynamic_lookup -install_name /x -o $O/aap.dylib $O/aap.o $O/libSystem.tbd
python3 - $O <<'P'
import subprocess, sys, struct
o = sys.argv[1]; d = open(o + '/aap.dylib', 'rb').read(); n, p = struct.unpack('<I', d[16:20])[0], 28; S = {}
for _ in range(n):
    c, s = struct.unpack('<II', d[p:p+8])
    if c == 1:
        for i in range(struct.unpack('<I', d[p+48:p+52])[0]):
            q = p + 56 + i * 68; S[d[q:q+16].rstrip(b'\0')] = struct.unpack('<3I', d[q+32:q+44])
    p += s
assert set(S) == {b'__text', b'__const', b'__cstring'}, S   # anything else would need fixing up when loaded
a0 = S[b'__text'][0]; b = bytearray(max(a + n for a, n, _ in S.values()) - a0)
for a, n, f in S.values(): b[a-a0:a-a0+n] = d[f:f+n]
sy = {l.split()[2]: int(l.split()[0], 16) - a0 for l in subprocess.run(['xcrun', 'nm', o + '/aap.dylib'], capture_output=True, text=True).stdout.splitlines() if len(l.split()) == 3}
assert struct.unpack('<I', b[sy['_links']:sy['_links']+4])[0] == 0x50414131
open(o + '/blob.h', 'w').write('enum { ENTRY = %d, LINKS = %d, HEARD = %d, PRESSED = %d, NAMED = %d };\nstatic const uint8_t blob[] = {%s};\n' % (sy['_entry'], sy['_links'], sy['_heard'], sy['_pressed'], sy['_named'], ','.join(map(str, b))))
P
