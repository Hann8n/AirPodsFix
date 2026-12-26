// Between BTServer (aap.c) and the rows in Settings (settings.m), over notify(3): each name carries 64 bits, and nothing runs until one is posted.
#define N_STATUS "io.github.hann8n.podfix.status"  // from BTServer
#define N_SET "io.github.hann8n.podfix.set"        // from Settings: setting << 8 | value (0x0d noise mode, 0x1b noise cancellation with one AirPod, 0x26 personalized volume; 1 on, 2 off), 0 just to open the channel
#define MANUAL "/var/mobile/Library/Preferences/io.github.hann8n.podfix.manual"  // there when AirPods shouldn't connect by themselves
// status: 0-7 left %, 8-15 right %, 16-23 case % (255 unknown), 24-26 noise mode (1 off, 2 cancellation, 3 transparency, 4 adaptive, 0 unknown),
// 27-28 one AirPod, 29-30 personalized volume (1 on, 2 off, 0 unknown),
// 32 channel open, 33-35 left, right, case charging, 40-63 last three bytes of the address
// What the stem does, four bits each: double press left, right, press and hold left, right. Settings saves it here and sends it as 1 << 16 | keys.
#define KEYS "/var/mobile/Library/Preferences/io.github.hann8n.podfix.keys"
enum { BACKWARD = 1, FORWARD, TOGGLE, NOTHING, NATIVE, KEYS_USUAL = NATIVE << 12 | NATIVE << 8 | FORWARD << 4 | BACKWARD };  // NATIVE: noise control
