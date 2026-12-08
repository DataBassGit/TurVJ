/* osc_map.h - Open Sound Control in: every control has an address, made for it.
 *
 * An OSC message is an address and a list of numbers (/layer/0/opacity 0.5).
 * Here the addresses are not a separate table to keep in step with the app:
 * every control (core/control.h) gets its address automatically when it is
 * declared, generated from what the control already is - its kind and its
 * indices. tv_osc_declare_all() declares the whole vocabulary of performer
 * actions at once, so from the moment an osc_map exists every control can be
 * reached over the wire, and a new control declared later gets its address
 * the same way.
 *
 * The address of a control (L = layer 0..3, C = column 0..31, F = effect
 * slot, P = parameter 0..7):
 *
 *   /layer/L/slot/C        trigger that clip or generator (button)
 *   /column/C              trigger a whole column (button)
 *   /layer/L/clear         stop the layer (button)
 *   /layer/L/bypass        mute the layer (toggle)
 *   /layer/L/fx/F          effect F of the layer on/off (toggle)
 *   /master/fx/F           master effect F on/off (toggle)
 *   /layer/L/blend/next    blend mode one step forward (button)
 *   /layer/L/blend/prev    blend mode one step back (button)
 *   /layer/L/xition/next   transition kind one step forward (button)
 *   /layer/L/xition/prev   transition kind one step back (button)
 *   /layer/L/side/a        crossfader side A (toggle against none and B)
 *   /layer/L/side/b        crossfader side B
 *   /layer/L/select        select the layer for the parameter controls
 *   /layer/L/slicelayer    the beat slicer covers the layer or not (toggle)
 *   /layer/L/opacity       opacity, 0..1
 *   /layer/L/transition    transition time, 0..1 maps to 0..5 s
 *   /master/opacity        master level, 0..1
 *   /master/crossfade      crossfader, 0 = side A .. 1 = side B
 *   /param/P               parameter P of the selected layer's focus, 0..1
 *   /slice/N               hold the beat slicer at note N (1, 2, 4 .. 32)
 *   /blackout              blackout (toggle)
 *   /freeze                freeze (toggle)
 *   /tap                   tap tempo (button)
 *   /accent                shaders follow the beat or ignore it (toggle)
 *   /bpmreset              tempo back to 120 BPM (button)
 *
 * A message with no numbers presses a button; toggles take any number above
 * 0 as "on" and apply their flip once per message. Continuous controls clamp
 * to 0..1. Addresses are matched exactly, case sensitively.
 *
 * Pure C, no I/O: unit-tested (tests/test_osc_map.c). The UDP side is
 * app/osc.c.
 */
#ifndef TV_OSC_MAP_H
#define TV_OSC_MAP_H

#include "control.h"
#include "deck.h"
#include "slice.h"

#include <stddef.h>

#define TV_OSC_MAX_ADDRESSES 512 /* the whole vocabulary is about 240 */
#define TV_OSC_ADDR_LEN 64
#define TV_OSC_MAX_ARGS 8   /* numbers kept from one message */
#define TV_OSC_MAX_MSGS 16  /* messages kept from one packet (bundles) */

typedef struct {
    char addr[TV_OSC_ADDR_LEN];
    tv_ctl ctl;
} tv_osc_entry;

typedef struct {
    tv_osc_entry items[TV_OSC_MAX_ADDRESSES];
    int count;
} tv_osc_map;

/* One decoded OSC message: an address and up to TV_OSC_MAX_ARGS numbers. */
typedef struct {
    char addr[TV_OSC_ADDR_LEN];
    float vals[TV_OSC_MAX_ARGS];
    int nvals;
} tv_osc_msg;

/* No addresses declared. */
void tv_osc_map_init(tv_osc_map *m);

/* Declares one control: generates its address from kind and indices and adds
 * it to the map (replacing any entry that already has that address). Returns
 * the index of the entry, or -1 if the map is full or the kind is unknown. */
int tv_osc_declare(tv_osc_map *m, tv_ctl ctl);

/* Declares every control of the vocabulary: all layers and columns, both
 * effect slots per layer and on the master, the slicer's notes and the eight
 * parameters. Idempotent: declaring twice does not duplicate. */
void tv_osc_declare_all(tv_osc_map *m);

/* The address of a control, generated from its kind and indices. Returns the
 * length written, or 0 if cap is too small, the kind is unknown, or the
 * indices are outside what the kind addresses (a slice step with no note). */
size_t tv_osc_address_gen(char *out, size_t cap, tv_ctl_kind kind, int a, int b);

/* The declared address of a control, or NULL if it was never declared. */
const char *tv_osc_address_of(const tv_osc_map *m, const tv_ctl *ctl);

/* Index of the entry with exactly this address, or -1. */
int tv_osc_lookup(const tv_osc_map *m, const char *addr);

/* Decodes one OSC packet into up to `max` messages. A plain message decodes
 * to one; a bundle is unwrapped (nested bundles too, to a depth of 4) and its
 * messages come out in order. Numbers are kept as floats: int32, float32 and
 * float64 arguments become values, true/false become 1/0, strings and blobs
 * are skipped. Returns the number of messages decoded, or 0 if the packet is
 * damaged or holds no message. */
int tv_osc_decode(const unsigned char *buf, int len, tv_osc_msg *out, int max);

/* Applies one decoded message: looks its address up and carries it out with
 * tv_control_apply(). A message without numbers presses a button (value 1);
 * for a continuous control it changes nothing. Returns 1 if anything was
 * applied, 0 if the address is unknown or the action did nothing. */
int tv_osc_map_apply(tv_osc_map *m, const tv_osc_msg *msg, tv_control *c, double now);

/* Text form for tests and hand driving: one command per line,
 *     /layer/0/opacity 0.5
 * with the address and its number separated by a space or a comma; '#' starts
 * a comment. Unknown addresses and damaged lines are skipped. Returns the
 * number of commands applied. */
int tv_osc_map_apply_text(tv_osc_map *m, const char *text, tv_control *c, double now);

#endif