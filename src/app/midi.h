/* midi.h - MIDI in and LED feedback out, through the ALSA sequencer.
 *
 * TurVJ opens one sequencer port ("TurVJ") and connects every hardware MIDI
 * input it finds to it, also ones that appear later (a controller plugged in
 * during the show, a Bluetooth LE controller that connects). USB and BLE
 * controllers look the same to the sequencer, so there is one code path.
 * PipeWire's bridge ports and "Midi Through" are left alone.
 *
 * Incoming notes and control changes go through the map (core/midi_map.h) to
 * performer actions. If a connected controller is an Akai APC mini mk1 (client
 * name "APC MINI"), its button LEDs are kept in step with the composition.
 *
 * Without the sequencer (no /dev/snd/seq, no permission) tv_midi_open returns
 * NULL and TurVJ runs without MIDI.
 */
#ifndef TV_MIDI_H
#define TV_MIDI_H

#include "../core/midi_map.h"
#include "app.h"

typedef struct tv_midi tv_midi;

/* Opens the sequencer. `map_path` is where learned bindings are stored: if
 * the file exists it is loaded, otherwise the APC mini mk1 preset is used. */
tv_midi *tv_midi_open(const char *map_path);
void tv_midi_close(tv_midi *m);

/* Call once per frame: connects new controllers (checked twice a second),
 * applies incoming messages to the composition, and updates the LEDs. */
void tv_midi_poll(tv_midi *m, tv_app *app, double now);

/* MIDI learn: binds the next note or control change to `ctl` and saves the
 * map. The result is announced through tv_app_notify(). */
void tv_midi_learn(tv_midi *m, tv_ctl ctl);

/* Number of controllers currently connected, and the name of the last one
 * ("" if none), for the UI. */
int tv_midi_device_count(const tv_midi *m);
const char *tv_midi_device_name(const tv_midi *m);

#endif
