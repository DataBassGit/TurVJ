/* comp_io.h - a composition (core/deck.h) as text, for save, load and autosave.
 *
 * Line-based, human-readable, one statement per line; unknown statements are
 * ignored so newer files load in older builds. Names (which may contain
 * spaces) are always the rest of the line.
 *
 *     turvj 1
 *     master 1.000
 *     crossfade 0.500
 *     bpm 120.00
 *     columns <how many columns the grid has>     (8 if the line is missing)
 *     slicelayers <bits>                           (layers the beat slicer covers, bit 0 = layer 1; only if not all)
 *     masterfx <index> <enabled> <params> <file name>
 *     layer <index> <opacity> <blend> <side> <transition> <bypass>
 *     xition <layer> <token>                       (only if not "fade"; see tv_xition_id())
 *     fx <layer> <index> <enabled> <params> <file name>
 *     slot <layer> <column> clip|source <params> <file name>
 *     text <layer> <column> <the slot's text>      (after its slot line)
 *
 * <params> is one token: up to 8 values separated by commas, no spaces, each
 * 0..1 (normalised) or -1 for "the shader's default"; missing ones are -1.
 * Example: "0.25,-1,1" sets the first and third parameter.
 *
 * What is playing, blackout and freeze are deliberately not stored: a loaded
 * composition starts silent. Pure C, unit-tested (tests/test_deck.c).
 * Reading and writing the file itself is the caller's job.
 */
#ifndef TV_COMP_IO_H
#define TV_COMP_IO_H

#include "deck.h"

#include <stddef.h>

/* Writes the deck as text. Returns the length (excluding the NUL), or 0 if
 * cap is too small. 64 kB is always enough. */
size_t tv_comp_write(const tv_deck *d, char *out, size_t cap);

/* Parses text into *d (which is re-initialised first). Out-of-range indices
 * and values are skipped or clamped, never trusted. Returns 0 on success, -1
 * if the text does not start with a "turvj <version>" line this build knows;
 * the reason goes to err. */
int tv_comp_parse(const char *text, tv_deck *d, char *err, size_t err_len);

#endif
