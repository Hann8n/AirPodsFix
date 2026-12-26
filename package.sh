#!/bin/sh
# Builds dist/debs/….deb. The iPod signs the programs with its ldid: IPOD is a command that runs its argument there, such as "ssh root@address". Installs nothing.
set -e
cd "$(dirname "$0")"; sh build.sh; O=build; I="${IPOD:-$HOME/.config/hevy-ipod/ipod}"
B=System/Library/PreferenceBundles/BluetoothSettings.bundle; mkdir -p $O/tree/$B
$I 'cat > /tmp/podfix.ent' < ent.plist
sign() { $I "cat > /tmp/podfix.sign; cd /tmp; ldid -S$3 podfix.sign && cat podfix.sign; rm -f podfix.sign" < $O/$1 > $O/tree/$2; [ -s $O/tree/$2 ]; chmod 755 $O/tree/$2; }
sign podfix usr/libexec/podfix podfix.ent
sign connect/podfix-connect usr/libexec/podfix-connect
sign settings/AirPodsSettings $B/AirPodsSettings
$I 'rm -f /tmp/podfix.ent'
cp deb/io.github.hann8n.podfix.plist $O/tree/Library/LaunchDaemons/
# Apple's Info.plist with only the program's name changed; postinst puts it in place
plutil -replace CFBundleExecutable -string AirPodsSettings -o $O/tree/$B/AirPodsSettings.plist settings/Info.apple.plist
python3 tools/deb.py $O/tree deb/DEBIAN dist
