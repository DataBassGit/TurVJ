/* remote.h - the web interface's commands and its view of the state.
 *
 * The web server (app/web.c) only moves bytes: text commands in, JSON out.
 * What a command means, and what the state looks like as JSON, is defined
 * here, without sockets or threads, so it can be unit-tested
 * (tests/test_remote.c). The formats are documented in docs/WEB.md.
 *
 * Commands arrive from the network: every index and value is checked, and a
 * malformed line changes nothing.
 */
#ifndef TV_REMOTE_H
#define TV_REMOTE_H

#include "control.h"
#include "cues.h"

#include <stddef.h>

typedef struct {
    tv_control *ctl; /* the composition and tempo it acts on */
    tv_cues *cues;
    int want_save; /* set by the "save" command; the caller saves and clears it */
} tv_remote;

/* Applies one command line (without the line end). Returns 1 if it was a
 * valid command (even if it changed nothing, e.g. triggering an empty slot),
 * 0 if it is malformed or names something out of range. */
int tv_remote_apply(tv_remote *r, const char *line, double now);

/* Facts the JSON needs that are not in the deck. */
typedef struct {
    double fps;
    const char *output;                 /* e.g. "HDMI 1280x720", or "" */
    int librev;                         /* changes when the shader library changed */
    const char *layer_error[TV_LAYERS]; /* "" or NULL = none */
} tv_remote_extra;

/* Writes the state as JSON (the /api/state document). Returns the length, or
 * 0 if cap is too small (a 32-column grid needs about 4 x 32 slots x 230 bytes, so give it 128 kB). */
size_t tv_remote_state_json(const tv_remote *r, const tv_remote_extra *x, double now, char *out, size_t cap);

/* Appends `s` to out as a JSON string literal (with the quotes), escaping
 * what must be escaped. Returns the new length, or 0 if it does not fit. */
size_t tv_json_string(char *out, size_t cap, size_t n, const char *s);

#endif
