/* slice.h - the arithmetic of the beat slicer.
 *
 * While the slicer is held, the layers it covers repeat a slice of what they
 * were showing: a note's length (1/1 .. 1/32 of a 4/4 bar) at the current
 * tempo. The first pass of the slice plays live while its pictures are kept;
 * every pass after that replays them. The content underneath keeps running, so
 * on release the layers continue where they would have been without it.
 *
 * Pure C, unit-tested (tests/test_slice.c).
 */
#ifndef TV_SLICE_H
#define TV_SLICE_H

#define TV_SLICE_STEPS 6 /* 1/1, 1/2, 1/4, 1/8, 1/16, 1/32 */

/* The note of step 0..TV_SLICE_STEPS-1 as its divisor (1, 2, 4 .. 32);
 * 0 if there is no such step. */
int tv_slice_div(int step);

/* 1 if `div` is one of those divisors. */
int tv_slice_valid(int div);

/* Length in seconds of a 1/div note. 0 if div or bpm is not usable. */
double tv_slice_seconds(double bpm, int div);

/* Where in the slice a moment is. `start` = when the slice began, `len` its
 * length. Returns the seconds since the start of the slice (0 <= x < len once
 * replaying) and sets *replay to 0 during the first, live pass and to 1 after
 * it. With len <= 0 it is always the live pass. */
double tv_slice_phase(double start, double len, double now, int *replay);

/* Which kept picture to show at `phase`: `at[i]` is when picture i appeared
 * within the first pass, ascending. Returns the last one that had appeared by
 * then; before the first one appeared, the first (the picture that was showing
 * at the start is not kept); -1 if nothing was kept. */
int tv_slice_pick(const double *at, int n, double phase);

#endif
