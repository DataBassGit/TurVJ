/* midi_map.h - which MIDI message does what: bindings, MIDI learn, APC mini.
 *
 * A binding ties one incoming message (note or control change, channel,
 * number, with or without the shift button held) to one performer action
 * (core/control.h). tv_midimap_feed() translates a message into an action;
 * the caller applies it. No ALSA here: pure C, unit-tested
 * (tests/test_midi_map.c). The ALSA side is app/midi.c.
 *
 * The built-in preset is for the Akai APC mini mk1 (the user's controller):
 *
 *   8x8 grid, notes 0..63 (row 0 = bottom row, 8 notes per row)
 *     rows 7..4 (top four)   clip slots of layers 4..1, columns 1..8 - or, when
 *                            the grid is wider and the panel has scrolled, the
 *                            8 columns the panel shows (tv_control.column_offset)
 *     rows 3..0              functions of layers 4..1, by column:
 *                            1 mute, 2 fx1, 3 fx2, 4 blend back, 5 blend
 *                            forward, 6 side A, 7 side B, 8 select the layer
 *                            for the parameter faders
 *   round buttons, right side, notes 82..89 (top to bottom)
 *     82..85 stop layer 4..1, 86 tap tempo, 87 freeze, 88 blackout,
 *     89 master fx 1 on/off
 *   bottom buttons, notes 64..71     trigger column 1..8 (of the columns shown)
 *   shift, note 98                   held: second function of the faders
 *   faders, CC 48..56
 *     1-4 opacity of layers 1-4, 5-8 parameters 1-4 of the selected layer
 *     (with shift: parameters 5-8), 9 master (with shift: crossfader)
 *
 * LEDs of the mk1 are set with note-on velocities: 0 off, 1 green, 2 green
 * blinking, 3 red, 4 red blinking, 5 yellow, 6 yellow blinking; the round and
 * bottom buttons know only 0 off, 1 on, 2 blinking. The mk2 uses a different
 * LED protocol and is not supported for LED feedback.
 */
#ifndef TV_MIDI_MAP_H
#define TV_MIDI_MAP_H

#include "control.h"

#include <stddef.h>

#define TV_MIDI_MAX_BINDINGS 256

typedef enum { TV_MIDI_NOTE = 0, TV_MIDI_CC = 1 } tv_midi_type;

typedef struct {
    unsigned char type;    /* tv_midi_type */
    unsigned char channel; /* 0..15 */
    unsigned char number;  /* note or controller number, 0..127 */
    unsigned char shift;   /* 1 = only while the shift button is held, 0 = only while it is not */
    tv_ctl ctl;
} tv_midi_binding;

typedef struct {
    tv_midi_binding items[TV_MIDI_MAX_BINDINGS];
    int count;
    int shift_note; /* note that acts as shift (on any channel), -1 = none */
    int shift_held;
    int learning; /* 1 = the next note or CC is bound to `learn` */
    tv_ctl learn;
} tv_midi_map;

/* No bindings, no shift button. */
void tv_midimap_init(tv_midi_map *m);

/* Replaces all bindings with the APC mini mk1 preset described above. */
void tv_midimap_apc_mini_mk1(tv_midi_map *m);

/* Adds a binding, replacing any existing binding of the same message (same
 * type, channel, number and shift state). Returns 0, or -1 if the table is
 * full or an argument is out of range. */
int tv_midimap_bind(tv_midi_map *m, tv_midi_type type, int channel, int number, int shift, tv_ctl ctl);

/* MIDI learn: the next note-on or control change (other than the shift
 * button) is bound to `ctl`, with the shift state held at that moment. */
void tv_midimap_learn_start(tv_midi_map *m, tv_ctl ctl);
void tv_midimap_learn_cancel(tv_midi_map *m);

/* Result of feeding one message. */
enum {
    TV_MIDI_IGNORED = 0, /* nothing bound to it (or it was the shift button) */
    TV_MIDI_ACTION = 1,  /* *ctl and *value are an action to apply */
    TV_MIDI_LEARNED = 2  /* the message was bound by MIDI learn; nothing to apply */
};

/* Translates one message. `value` is the velocity or controller value 0..127
 * (a note-off is fed as a note with value 0). For actions, *out_value is
 * value/127 for continuous controls and 1 or 0 (pressed/released) for buttons. */
int tv_midimap_feed(tv_midi_map *m, tv_midi_type type, int channel, int number, int value, tv_ctl *ctl,
                    float *out_value);

/* Text form, one binding per line:
 *     shift <note>
 *     bind note|cc <channel> <number> <shift 0|1> <action name> <a> <b>
 * tv_midimap_write returns the length, or 0 if cap is too small (16 kB is
 * always enough). tv_midimap_parse replaces the map; unknown lines and
 * out-of-range values are skipped; returns the number of bindings read. */
size_t tv_midimap_write(const tv_midi_map *m, char *out, size_t cap);
int tv_midimap_parse(tv_midi_map *m, const char *text);

/* The velocity to send to an APC mini mk1 button so that its LED shows the
 * state of the composition; -1 if `note` is not a button with an LED.
 * `beat` is the tempo's beat position (the tap button blinks with it). */
int tv_apc_mk1_led(const tv_deck *d, const tv_control *c, int note, double beat);

#endif
