/* Tests for core/padmap.c: the device's button numbers and D-pad repeat. */
#include "core/padmap.h"
#include "t.h"

#include <string.h>

int main(void)
{
    /* The numbering measured on the device ("H700 Gamepad"). */
    CHECK(tv_padmap_from_joy(0) == TV_BTN_B);
    CHECK(tv_padmap_from_joy(1) == TV_BTN_A);
    CHECK(tv_padmap_from_joy(2) == TV_BTN_Y);
    CHECK(tv_padmap_from_joy(3) == TV_BTN_X);
    CHECK(tv_padmap_from_joy(8) == TV_BTN_SELECT);
    CHECK(tv_padmap_from_joy(9) == TV_BTN_START);
    CHECK(tv_padmap_from_joy(10) == TV_BTN_MENU);
    CHECK(tv_padmap_from_joy(13) == TV_BTN_UP);
    CHECK(tv_padmap_from_joy(16) == TV_BTN_RIGHT);
    CHECK(tv_padmap_from_joy(11) == TV_BTN_NONE);
    CHECK(tv_padmap_from_joy(99) == TV_BTN_NONE);
    CHECK(tv_padmap_from_joy(-1) == TV_BTN_NONE);
    CHECK(strcmp(tv_padmap_name(TV_BTN_A), "A") == 0);
    CHECK(strcmp(tv_padmap_name(TV_BTN_NONE), "?") == 0);

    tv_pad_state s;
    tv_pad_init(&s);
    CHECK(tv_pad_repeat(&s, 0) == TV_BTN_NONE);

    tv_pad_set(&s, TV_BTN_DOWN, 1, 1000);
    CHECK(tv_pad_held(&s, TV_BTN_DOWN));
    CHECK(tv_pad_repeat(&s, 1000 + TV_PAD_REPEAT_DELAY_MS - 1) == TV_BTN_NONE);
    CHECK(tv_pad_repeat(&s, 1000 + TV_PAD_REPEAT_DELAY_MS) == TV_BTN_DOWN);
    CHECK(tv_pad_repeat(&s, 1000 + TV_PAD_REPEAT_DELAY_MS + 1) == TV_BTN_NONE);
    CHECK(tv_pad_repeat(&s, 1000 + TV_PAD_REPEAT_DELAY_MS + TV_PAD_REPEAT_RATE_MS) == TV_BTN_DOWN);

    /* a newer direction takes over; releasing the old one does not stop it */
    tv_pad_set(&s, TV_BTN_RIGHT, 1, 3000);
    tv_pad_set(&s, TV_BTN_DOWN, 0, 3001);
    CHECK(!tv_pad_held(&s, TV_BTN_DOWN));
    CHECK(tv_pad_repeat(&s, 3000 + TV_PAD_REPEAT_DELAY_MS) == TV_BTN_RIGHT);
    tv_pad_set(&s, TV_BTN_RIGHT, 0, 4000);
    CHECK(tv_pad_repeat(&s, 9000) == TV_BTN_NONE);

    /* other buttons never repeat */
    tv_pad_set(&s, TV_BTN_A, 1, 5000);
    CHECK(tv_pad_held(&s, TV_BTN_A));
    CHECK(tv_pad_repeat(&s, 9000) == TV_BTN_NONE);

    /* clock wrap-around */
    tv_pad_init(&s);
    tv_pad_set(&s, TV_BTN_UP, 1, 0xFFFFFF00u);
    CHECK(tv_pad_repeat(&s, 0xFFFFFFF0u) == TV_BTN_NONE);
    CHECK(tv_pad_repeat(&s, 0xFFFFFF00u + TV_PAD_REPEAT_DELAY_MS) == TV_BTN_UP);

    /* out-of-range buttons are ignored */
    tv_pad_set(&s, TV_BTN_NONE, 1, 0);
    tv_pad_set(&s, TV_BTN_COUNT, 1, 0);
    CHECK(!tv_pad_held(&s, TV_BTN_NONE));

    T_DONE();
}
