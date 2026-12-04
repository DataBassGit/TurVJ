/* tempo.h - tap tempo and the beat clock that shaders see as u_beat.
 *
 * Tap the beat a few times: the tempo becomes the average of the last (up to
 * TV_TEMPO_TAPS-1) intervals, and the beat phase restarts at the last tap, so
 * beat-synced effects land on the taps. A pause longer than 2 seconds starts a
 * new measurement. Pure C, unit-tested (tests/test_control.c).
 */
#ifndef TV_TEMPO_H
#define TV_TEMPO_H

#define TV_TEMPO_TAPS 5

typedef struct {
    double bpm;
    double origin; /* time of beat 0 */
    double taps[TV_TEMPO_TAPS];
    int n_taps;
} tv_tempo;

/* 120 BPM, beat 0 at time `now`. */
void tv_tempo_init(tv_tempo *t, double now);

/* Registers a tap at time `now`. Returns 1 if the tempo changed (two or more
 * taps in the current run), 0 for the first tap of a run. Tempos outside
 * 30..300 BPM are ignored. */
int tv_tempo_tap(tv_tempo *t, double now);

/* Sets the tempo directly, keeping the current beat position continuous. */
void tv_tempo_set_bpm(tv_tempo *t, double bpm, double now);

/* Beats elapsed at `now` (fractional part = position inside the beat). */
double tv_tempo_beat(const tv_tempo *t, double now);

#endif
