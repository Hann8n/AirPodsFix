#!/bin/sh
# Builds podfix (armv7, iOS 9) and its package. Needs Xcode.
set -e
cd "$(dirname "$0")"; O=build; rm -rf $O; mkdir -p $O/tree/usr/libexec $O/tree/Library/LaunchDaemons
xcrun clang -target armv7-apple-ios9.0 -c stub.s -o $O/stub.obj
python3 - $O <<'P'
import subprocess, struct, sys
o = sys.argv[1]; d = open(o + '/stub.obj', 'rb').read()
n, p = struct.unpack('<I', d[16:20])[0], 28
for _ in range(n):
    c, s = struct.unpack('<II', d[p:p+8])
    if c == 1: size, off, _, _, nrel = struct.unpack('<5I', d[p+56+36:p+56+56])
    p += s
sym = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.run(['xcrun', 'nm', o + '/stub.obj'], capture_output=True, text=True).stdout.split('\n') if len(l.split()) == 3}
lits, heard, event, named = sym['_lits'], sym['_heard'], sym['_event'], sym['_named']
assert nrel == 0 and size <= 0x120 and lits == size - 24, (nrel, size, lits)
b = d[off:off+size]; open(o + '/stub.bin', 'wb').write(b)
open(o + '/stub.h', 'w').write('#include <stdint.h>\n#define STUB_LITS %d\n#define STUB_HEARD %d\n#define STUB_EVENT %d\n#define STUB_NAMED %d\nstatic const uint8_t stub[] = {%s};\n' % (lits, heard, event, named, ','.join(map(str, b))))
print('stub', size, 'bytes, literals at', lits)
P
sh aap/build.sh
xcrun clang -target armv7-apple-ios9.0 -isysroot "$(xcrun --sdk iphoneos --show-sdk-path)" -I$O -I$O/aap -I. -marm -Os -Wall -c podfix.c -o $O/podfix.o
python3 tools/stubs.py $O
xcrun ld -arch armv7 -platform_version ios 9.0 9.3 -execute -pie -e _main -dead_strip -o $O/podfix $O/podfix.o $O/stubs/*.tbd "$(xcrun clang -print-resource-dir)/lib/darwin/libclang_rt.ios.a"
file $O/podfix

# test tool, not packaged
O=build/aap; K="$(xcrun --sdk iphoneos --show-sdk-path)"
mkdir $O/lnk; xcrun clang -target armv7-apple-ios9.0 -isysroot "$K" -Ibuild -I$O -I. -marm -Os -Wall -c aap/probe.c -o $O/lnk/probe.o
python3 tools/stubs.py $O/lnk
xcrun ld -arch armv7 -platform_version ios 9.0 9.3 -execute -pie -e _main -dead_strip -o $O/probe $O/lnk/probe.o $O/lnk/stubs/*.tbd "$(xcrun clang -print-resource-dir)/lib/darwin/libclang_rt.ios.a"
file $O/probe

# the rows in Settings
O=build/settings; mkdir $O; xcrun clang -target armv7-apple-ios9.0 -isysroot "$K" -marm -Os -Wall -Wno-objc-method-access -Wno-undeclared-selector -c settings/settings.m -o $O/settings.o
python3 tools/stubs.py $O
xcrun ld -arch armv7 -platform_version ios 9.0 9.3 -dylib -dead_strip -install_name /System/Library/PreferenceBundles/BluetoothSettings.bundle/AirPodsSettings -o $O/AirPodsSettings $O/settings.o $O/stubs/*.tbd "$(xcrun clang -print-resource-dir)/lib/darwin/libclang_rt.ios.a"
file $O/AirPodsSettings

# asks iOS to connect the AirPods
O=build/connect; mkdir $O; xcrun clang -target armv7-apple-ios9.0 -isysroot "$K" -marm -Os -Wall -c connect.m -o $O/connect.o
python3 tools/stubs.py $O
xcrun ld -arch armv7 -platform_version ios 9.0 9.3 -execute -pie -e _main -dead_strip -o $O/podfix-connect $O/connect.o $O/stubs/*.tbd "$(xcrun clang -print-resource-dir)/lib/darwin/libclang_rt.ios.a"
file $O/podfix-connect
