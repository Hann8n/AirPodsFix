#include <stdint.h>
// Shared by the code inside BTServer (aap.c) and the tool that loads and reads it (probe.c).
typedef struct { uint16_t len; uint8_t b[62]; } Msg;
typedef struct {
    uint32_t want;       // set by the tool: 1 open, 0 close
    uint32_t stage;      // 0 idle, 1 connecting, 2 open, 3 hello sent, 4 answered, 5 subscribed, 6 ready, 7 features sent, 8 closing, 9 gave up
    uint32_t result, closes, busy, ticks, count;
    uint16_t cid, pad; uint8_t peer[8]; uint32_t policy[12];
    uint32_t fails, wait, presses; // presses: reported by the AirPods and passed on
    uint32_t level, shown, job;            // battery: lower of the two buds, 0 unknown; what iOS was told; telling it now
    uint8_t bud[4];                        // left, right, case, unused; 255 unknown
    uint8_t fw[24];                        // firmware version of the AirPods
    uint32_t again;                        // when to ask for press reports once more, 0 done
    uint32_t worn, paused, removed;        // 1 + buds in ears, 0 unknown; we paused because one came out (0 or 1); when
    uint32_t at[48];                       // when each report came
    uint32_t mode, one, vol, wish, charging; // settings now, 0 unknown; one to change (0 none), as in names.h; bit per bud
    uint32_t known, starting;              // registered with notifyd; about to open
    int status, set;                       // notify tokens
    uint64_t told;                         // status last published
    uint32_t own, claim, sound;            // the AirPods answer to us, not another connected device; ask for that; last sound
    uint32_t naming; char name[64];        // the name the AirPods give themselves; not yet passed to iOS
    uint32_t mr, orders, refused; void *from; // iOS's media control; commands it took and refused; headphones last pressed
    uint32_t keys;                         // what the stem does, see names.h; set by the tool, then by Settings
    uint32_t block[5], desc[2]; uint8_t cmd[12];
    Msg msg[48];         // the last 48 reports
} State;
typedef struct {         // filled in by the tool
    State *s; uint32_t connect, write, close, next, table, count, manager, event, devices, find, global_queue, async_f, set_level, no_level, battery, notify, clock, player, lock, unlock, after_f, time, n_register, n_check, n_get, n_set, n_post, global_block, name_new, name_free, name_get, name_diff, stamp, name_set, name_say, dlopen, dlsym;
} Links;
#define LINKS_MAGIC 0x50414131
