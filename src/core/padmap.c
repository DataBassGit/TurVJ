/* padmap.c - see padmap.h. */
#include "padmap.h"

tv_button tv_padmap_from_joy(int joy_button)
{
    switch (joy_button) {
    case 0:
        return TV_BTN_B;
    case 1:
        return TV_BTN_A;
    case 2:
        return TV_BTN_Y;
    case 3:
        return TV_BTN_X;
    case 4:
        return TV_BTN_L1;
    case 5:
        return TV_BTN_R1;
    case 6:
        return TV_BTN_L2;
    case 7:
        return TV_BTN_R2;
    case 8:
        return TV_BTN_SELECT;
    case 9:
        return TV_BTN_START;
    case 10:
        return TV_BTN_MENU;
    case 13:
        return TV_BTN_UP;
    case 14:
        return TV_BTN_DOWN;
    case 15:
        return TV_BTN_LEFT;
    case 16:
        return TV_BTN_RIGHT;
    default:
        return TV_BTN_NONE;
    }
}

const char *tv_padmap_name(tv_button b)
{
    static const char *const names[TV_BTN_COUNT] = {"Up",     "Down", "Left",  "Right", "A",      "B",     "X",   "Y",
                                                    "L1",     "R1",   "L2",    "R2",     "Select", "Start", "Menu"};
    return b >= 0 && b < TV_BTN_COUNT ? names[b] : "?";
}

void tv_pad_init(tv_pad_state *s)
{
    s->held = 0;
    s->repeat_btn = TV_BTN_NONE;
    s->next_ms = 0;
}

/* Buttons that auto-repeat while held: the D-pad (walking the grid) and the
 * shoulder buttons (turning a value up or down). */
static int repeats(tv_button b)
{
    return b == TV_BTN_UP || b == TV_BTN_DOWN || b == TV_BTN_LEFT || b == TV_BTN_RIGHT || b == TV_BTN_L1 ||
           b == TV_BTN_R1 || b == TV_BTN_L2 || b == TV_BTN_R2;
}

void tv_pad_set(tv_pad_state *s, tv_button b, int down, uint32_t now_ms)
{
    if (b < 0 || b >= TV_BTN_COUNT) {
        return;
    }
    if (down) {
        s->held |= 1u << b;
        if (repeats(b)) {
            s->repeat_btn = b; /* the newest one repeats */
            s->next_ms = now_ms + TV_PAD_REPEAT_DELAY_MS;
        }
    } else {
        s->held &= ~(1u << b);
        if (s->repeat_btn == b) {
            /* An older repeating button that is still held takes over. */
            s->repeat_btn = TV_BTN_NONE;
            for (int i = 0; i < TV_BTN_COUNT; i++) {
                if ((s->held & (1u << i)) && repeats((tv_button)i)) {
                    s->repeat_btn = (tv_button)i;
                    s->next_ms = now_ms + TV_PAD_REPEAT_RATE_MS;
                    break;
                }
            }
        }
    }
}

int tv_pad_held(const tv_pad_state *s, tv_button b)
{
    return b >= 0 && b < TV_BTN_COUNT && (s->held & (1u << b)) != 0;
}

tv_button tv_pad_repeat(tv_pad_state *s, uint32_t now_ms)
{
    if (s->repeat_btn == TV_BTN_NONE) {
        return TV_BTN_NONE;
    }
    /* Signed difference keeps this correct across the 49-day wrap of the clock. */
    if ((int32_t)(now_ms - s->next_ms) < 0) {
        return TV_BTN_NONE;
    }
    s->next_ms = now_ms + TV_PAD_REPEAT_RATE_MS;
    return s->repeat_btn;
}
