/* Tests for core/slice.c (beat slicer arithmetic). */
#include "core/slice.h"
#include "t.h"

#include <math.h>

static int near(double a, double b)
{
    return fabs(a - b) < 1e-9;
}

int main(void)
{
    /* steps and divisors */
    CHECK(tv_slice_div(0) == 1 && tv_slice_div(3) == 8 && tv_slice_div(5) == 32);
    CHECK(tv_slice_div(-1) == 0 && tv_slice_div(TV_SLICE_STEPS) == 0);
    CHECK(tv_slice_valid(1) && tv_slice_valid(16) && tv_slice_valid(32));
    CHECK(!tv_slice_valid(0) && !tv_slice_valid(3) && !tv_slice_valid(64) && !tv_slice_valid(-4));

    /* lengths: a whole note at 120 BPM is two seconds */
    CHECK(near(tv_slice_seconds(120.0, 1), 2.0) && near(tv_slice_seconds(120.0, 4), 0.5));
    CHECK(near(tv_slice_seconds(120.0, 32), 0.0625) && near(tv_slice_seconds(60.0, 8), 0.5));
    CHECK(tv_slice_seconds(120.0, 0) == 0.0 && tv_slice_seconds(120.0, 5) == 0.0 && tv_slice_seconds(0.0, 4) == 0.0);

    /* the first pass is live, later ones replay from the start of the slice */
    int replay = 7;
    CHECK(near(tv_slice_phase(10.0, 0.5, 10.2, &replay), 0.2) && replay == 0);
    CHECK(near(tv_slice_phase(10.0, 0.5, 10.5, &replay), 0.0) && replay == 1);
    CHECK(near(tv_slice_phase(10.0, 0.5, 11.7, &replay), 0.2) && replay == 1);
    CHECK(near(tv_slice_phase(10.0, 0.5, 9.0, &replay), 0.0) && replay == 0);  /* clock stepped back */
    CHECK(near(tv_slice_phase(10.0, 0.0, 13.0, &replay), 3.0) && replay == 0); /* no length: never replays */

    /* which kept picture */
    const double at[] = {0.01, 0.04, 0.08};
    CHECK(tv_slice_pick(at, 0, 0.5) == -1);
    CHECK(tv_slice_pick(at, 3, 0.0) == 0); /* before the first appeared: still the first */
    CHECK(tv_slice_pick(at, 3, 0.01) == 0 && tv_slice_pick(at, 3, 0.05) == 1);
    CHECK(tv_slice_pick(at, 3, 0.08) == 2 && tv_slice_pick(at, 3, 9.0) == 2);
    CHECK(tv_slice_pick(at, 1, 0.5) == 0);

    T_DONE();
}
