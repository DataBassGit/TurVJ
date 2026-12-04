/* slice.c - see slice.h. */
#include "slice.h"

#include <math.h>

int tv_slice_div(int step)
{
    return step >= 0 && step < TV_SLICE_STEPS ? 1 << step : 0;
}

int tv_slice_valid(int div)
{
    for (int i = 0; i < TV_SLICE_STEPS; i++) {
        if (div == 1 << i) {
            return 1;
        }
    }
    return 0;
}

double tv_slice_seconds(double bpm, int div)
{
    if (!tv_slice_valid(div) || !(bpm > 0.0)) {
        return 0.0;
    }
    return 4.0 * 60.0 / bpm / (double)div; /* a bar is four beats */
}

double tv_slice_phase(double start, double len, double now, int *replay)
{
    double t = now - start;
    if (t < 0.0) {
        t = 0.0;
    }
    *replay = len > 0.0 && t >= len;
    return *replay ? fmod(t, len) : t;
}

int tv_slice_pick(const double *at, int n, double phase)
{
    int k = n > 0 ? 0 : -1;
    for (int i = 1; i < n && at[i] <= phase; i++) {
        k = i;
    }
    return k;
}
