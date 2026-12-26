# AirPods Fix for iOS 9.3.5

Newer AirPods (such as AirPods 4) connect to an iPod touch 5 on iOS 9.3.5, go silent and drop after about 30 seconds. This jailbreak package fixes that and adds what iOS 9 is missing:

- Play, pause, next and previous from the stem. Double press (right is next, left is previous) and press-and-hold can be changed for each side
- Pause when a bud comes out, play when one goes back in (within 5 minutes)
- The AirPods' real name, without " - Find My"
- In Settings > Bluetooth > (i): battery for each bud and the case, noise control, what happens with one AirPod in (change to Transparency by itself, or keep noise cancellation), Personalized Volume
- Automatic connecting when you turn the screen on

There is no app, and Substrate isn't needed. Rows show only for what your AirPods support.

**Tested only with** an iPod touch 5 (iPod5,1) on iOS 9.3.5 and AirPods 4 with noise cancelling, firmware 91. It needs iOS 9.3.5 (not 9.3.6) and checks Apple's Bluetooth code before touching it: if anything differs, it does nothing.

Download the .deb from [Releases](https://github.com/Hann8n/AirPodsFix/releases/latest) and install it with your package manager or `dpkg -i`. It restarts Bluetooth, so pause your music first. Removing the package puts everything back.

Known limits: with press-and-hold on Noise Control for both sides, the AirPods handle it and go through their own modes; if one side has another job, the other changes between Noise Cancellation and Transparency. Siri isn't offered. Giving press-and-hold another job, and what the AirPods do with one bud in, are new and barely tried on real AirPods. If a phone is using the AirPods, they answer the iPod's buttons only after you start music on the iPod.

## How it works

Two bugs in iOS 9's Bluetooth daemon, BTServer, cause the dropouts, and a third thing stops the stem working:

1. Audio packets carry a timestamp in milliseconds; Bluetooth audio expects samples, so it runs 44 times too slow. Fixed by counting samples, and by moving on by the real time passed when sending pauses for more than 0.1 s.
2. iOS answers the AirPods' `AT+XAPL` question as a modern iPhone would, then can't follow through. Fixed by answering ERROR, like a basic phone.
3. For a stem press, AirPods send "play" or "pause" by what iOS last told them, which can be a second late or missing, and iOS ignores the wrong one. Either now becomes the play/pause switch the lock screen uses (MediaRemote), as with a wired button.

`podfix` changes the running BTServer in memory. On disk, only the Settings page's `Info.plist` changes (see below). It checks the exact code first and leaves any other build alone.

- `podfix status` shows whether it's active, audio packets sent, the codec and the playback state (1 = playing); `podfix undo` takes it out; `podfix watch` (what the package runs) puts it back when Bluetooth restarts.
- `sh package.sh` builds the package on a Mac with Xcode; the iPod does the signing: `IPOD="ssh root@address" sh package.sh`. `test.py` runs the injected code in an emulator against a copy of BTServer.

Causes and addresses were found by [Pod Revive](https://github.com/qcom-toolbox/air-pod-legacy-fix) (GPL-3.0); the pause handling follows the idea in [ios6-airpods-fix](https://github.com/DaneBentley/ios6-airpods-fix) (MIT). Licence: GPL-3.0.

`tools/pklg.py` prints a readable timeline of an iOS Bluetooth recording. Turn Bluetooth off on other Apple devices when testing: they can take the AirPods.

Never run `once` or `undo` while music plays: the timestamps jump and the two buds go out of step until they reconnect (seen 2026-12-26). To load a new version, stop `watch`, `killall BTServer`, start the new `watch`.

## Control channel

`aap/aap.c` runs inside BTServer too and opens Apple's own AirPods control channel (L2CAP 0x1001) shortly after they connect. It is part of `podfix`.

- Battery: the lower of the two buds goes to iOS through BTServer's own code for headsets that report battery, so iOS shows it in the status bar. Seen working 2026-12-26.
- Double and triple press: AirPods 4 send these as plain "play" to iOS 9, so we ask for them to be reported on the channel. Seen working 2026-12-26 on firmware 91. Double on the right is next, on the left is previous; triple is previous.
  - With several devices connected, AirPods report presses only to the one that owns them (seen 2026-12-26: none with 2 or 3 devices, all after claiming). So we send setting 0x06 = 1 when playback starts here, never while it goes on, and ask for press reports again once they confirm.
- Name: over plain Bluetooth, AirPods add " - Find My". Their device information on this channel has the clean name; we set it with iOS's own routines, as UTF-8, and announce the change.
- Ear detection: taking a bud out pauses, putting one back within 5 minutes plays, also after both were out.
- Also readable: battery per bud, ear detection, noise-control mode. `podfix status` and `build/aap/probe show` print what has arrived and when.
- Presses go straight to MediaRemote. iOS's own way runs through a helper, BTAvrcp, which iOS ends when memory runs out (seen 01:01 and 01:28 on 2026-12-26), and its playback reports can be seconds late. If MediaRemote refuses, the old way is used with a best guess; `podfix status` counts both.

Method from [airpods-ios6](https://github.com/yaay/airpods-ios6) (MIT); protocol from [LibrePods](https://github.com/librepods-org/librepods) (GPL-3.0). BTServer 99.1 addresses are in `aap/load.h`.

`build/aap/probe selftest` runs `aap.c` on the iPod against stand-ins; `test.py` covers `stub.s` in an emulator.

Nothing polls: the channel opens 1.5 s after iOS first tells the headphones the playback state (on connecting), and each step follows the last answer. Audio packets only drive retries.

## Settings > Bluetooth > AirPods (i)

`settings/settings.m` adds the rows to iOS's own page.

- `Info.plist` of `BluetoothSettings.bundle` names our library as the page's program; it loads Apple's from the shared cache and wraps `-[BTSDeviceConfigController specifiers]`. It is in memory only while Settings has the page open. `postinst` keeps Apple's file as `Info.plist.apple`; `prerm` puts it back.
- Settings and BTServer talk over notify(3) with 64 bits a message (`aap/names.h`). BTServer posts only when something changed.
- Rows show only for connected AirPods (company 0x4C, product 0x20xx, same address as BTServer reports).
- The AirPods report With One AirPod (0x1b) and Personalized Volume (0x26) on connecting but don't confirm a change, so we note what we sent.
- Stem choices are saved in the file `KEYS` (`aap/names.h`); `podfix` hands them to BTServer when it starts, Settings when they change. Holds are only reported to us (setting 0x39, bit 8) when one has another job.
- Not offered: which modes press-and-hold goes through (0x1a). The AirPods never report it, so it would have to be guessed, stored and sent again on every connection.
- To put Apple's page back by hand: `mv Info.plist.apple Info.plist` in that bundle, `killall Preferences`.

## Automatic connecting

When the screen turns on, `podfix watch` starts `podfix-connect` (at most every 20 s), which asks iOS to connect paired AirPods once and leaves. It does nothing while sound plays or other headphones are connected. It uses about 60 ms of processor time when there is nothing to do; otherwise iOS calls the AirPods for a few seconds.

The usual way, listening for the case opening over Bluetooth LE, would keep the radio on all day and can't easily tell your AirPods from someone else's.

Turn it off with Connect Automatically on the AirPods' page (a marker file, `MANUAL` in `aap/names.h`).
