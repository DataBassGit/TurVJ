/* cues.h - a programmed show: a list of cues that plays itself.
 *
 * A cue says what each layer does when the cue starts (trigger a column, stop,
 * or stay as it is) and how long the cue lasts, in seconds or in beats of the
 * current tempo. While the list runs, tv_cues_tick() reports when the next cue
 * is due; the caller then applies that cue's triggers to the deck with
 * tv_cues_apply(). Pure C, unit-tested (tests/test_remote.c).
 */
#ifndef TV_CUES_H
#define TV_CUES_H

#include "deck.h"

#include <stddef.h>

#define TV_CUES_MAX 64
#define TV_CUE_KEEP (-1) /* leave the layer alone */
#define TV_CUE_STOP (-2) /* stop the layer */

typedef struct {
    char name[32];
    float duration; /* > 0; in seconds, or beats if in_beats */
    int in_beats;
    int cols[TV_LAYERS]; /* column 0..TV_COLUMNS-1, TV_CUE_KEEP or TV_CUE_STOP */
} tv_cue;

typedef struct {
    tv_cue list[TV_CUES_MAX];
    int count;
    int running;    /* 1 = advancing automatically */
    int loop;       /* 1 = after the last cue start again at the first */
    int index;      /* cue on air, -1 = none */
    double started; /* when the cue on air started (seconds) */
} tv_cues;

/* Empty list, looping on. */
void tv_cues_init(tv_cues *c);

/* Editing. Indices out of range and a full list are ignored (return -1);
 * durations are clamped to 0.1 .. 3600, columns to the valid values.
 * tv_cues_add appends and returns the new index. Deleting or moving keeps
 * `index` pointing at the same cue where possible. */
int tv_cues_add(tv_cues *c, const tv_cue *cue);
int tv_cues_set(tv_cues *c, int i, const tv_cue *cue);
int tv_cues_del(tv_cues *c, int i);
int tv_cues_move(tv_cues *c, int from, int to);

/* Transport. Each returns the index of a cue the caller must now apply, or -1.
 * go: put cue i on air (running state unchanged). play: run from the top.
 * next/prev: step by hand (wrapping only if loop). stop: stop advancing. */
int tv_cues_go(tv_cues *c, int i, double now);
int tv_cues_play(tv_cues *c, double now);
int tv_cues_next(tv_cues *c, double now);
int tv_cues_prev(tv_cues *c, double now);
void tv_cues_stop(tv_cues *c);

/* Length of the cue on air in seconds at the given tempo (0 if none). */
double tv_cues_current_seconds(const tv_cues *c, double bpm);

/* Call every frame. If the list runs and the cue on air has lasted its
 * duration, moves to the next and returns its index (apply it); at the end of
 * a non-looping list it stops and returns -1. Otherwise -1. */
int tv_cues_tick(tv_cues *c, double now, double bpm);

/* Carries out cue i on the deck at time `now`. Returns the number of layers
 * it changed. */
int tv_cues_apply(const tv_cues *c, int i, tv_deck *d, double now);

/* Parses the fields of one cue, "<duration> <s|b> <c0> <c1> <c2> <c3> <name>",
 * into *q (not yet clamped: tv_cues_add/set do that). Returns 1, or 0 if the
 * text does not have that form. */
int tv_cue_parse_fields(const char *p, tv_cue *q);

/* Text form, one cue per line (the name is the rest of the line):
 *     cueloop <0|1>
 *     cue <duration> <s|b> <c0> <c1> <c2> <c3> <name>
 * tv_cues_write returns the length, 0 if cap is too small (8 kB is enough).
 * tv_cues_parse reads such lines out of any text, ignoring every other line
 * (so the cues can live inside the composition file); returns the count. */
size_t tv_cues_write(const tv_cues *c, char *out, size_t cap);
int tv_cues_parse(tv_cues *c, const char *text);

#endif
