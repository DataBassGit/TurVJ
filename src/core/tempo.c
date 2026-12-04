/* tempo.c - see tempo.h. */
#include "tempo.h"

#define TAP_TIMEOUT_S 2.0
#define BPM_MIN 30.0
#define BPM_MAX 300.0

void tv_tempo_init(tv_tempo *t, double now)
{
    t->bpm = 120.0;
    t->origin = now;
    t->n_taps = 0;
}

int tv_tempo_tap(tv_tempo *t, double now)
{
    if (t->n_taps > 0 && now - t->taps[t->n_taps - 1] > TAP_TIMEOUT_S) {
        t->n_taps = 0;
    }
    if (t->n_taps == TV_TEMPO_TAPS) {
        for (int i = 1; i < TV_TEMPO_TAPS; i++) {
            t->taps[i - 1] = t->taps[i];
        }
        t->n_taps--;
    }
    t->taps[t->n_taps++] = now;
    if (t->n_taps < 2) {
        return 0;
    }
    double interval = (t->taps[t->n_taps - 1] - t->taps[0]) / (double)(t->n_taps - 1);
    if (interval <= 0.0) {
        return 0;
    }
    double bpm = 60.0 / interval;
    if (bpm < BPM_MIN || bpm > BPM_MAX) {
        return 0;
    }
    t->bpm = bpm;
    t->origin = now; /* the tap is a beat */
    return 1;
}

void tv_tempo_set_bpm(tv_tempo *t, double bpm, double now)
{
    if (bpm < BPM_MIN) {
        bpm = BPM_MIN;
    } else if (bpm > BPM_MAX) {
        bpm = BPM_MAX;
    }
    double beat = tv_tempo_beat(t, now);
    t->bpm = bpm;
    t->origin = now - beat * 60.0 / bpm;
}

double tv_tempo_beat(const tv_tempo *t, double now)
{
    return (now - t->origin) * t->bpm / 60.0;
}
