/* padmap.h - the handheld's buttons as TurVJ sees them, and key repeat.
 *
 * The built-in pad shows up as SDL joystick "H700 Gamepad" with plain buttons
 * (the D-pad is four buttons, there is no hat). This module maps the raw button
 * numbers to tv_button and implements auto-repeat for the D-pad and the shoulder
 * buttons, so holding a direction walks through the grid and holding L1/R1
 * keeps turning a value. No SDL here: pure logic, unit-tested.
 */
#ifndef TV_PADMAP_H
#define TV_PADMAP_H

#include <stdint.h>

typedef enum {
    TV_BTN_NONE = -1,
    TV_BTN_UP = 0,
    TV_BTN_DOWN,
    TV_BTN_LEFT,
    TV_BTN_RIGHT,
    TV_BTN_A,
    TV_BTN_B,
    TV_BTN_X,
    TV_BTN_Y,
    TV_BTN_L1,
    TV_BTN_R1,
    TV_BTN_L2,
    TV_BTN_R2,
    TV_BTN_SELECT,
    TV_BTN_START,
    TV_BTN_MENU,
    TV_BTN_COUNT
} tv_button;

/* Raw "H700 Gamepad" joystick button number -> tv_button (TV_BTN_NONE if the
 * number is not used: 11 and 12 are the stick clicks the Plus does not have). */
tv_button tv_padmap_from_joy(int joy_button);

/* Short Czech/English-neutral label of a button for hints, e.g. "A", "L1". */
const char *tv_padmap_name(tv_button b);

#define TV_PAD_REPEAT_DELAY_MS 350u
#define TV_PAD_REPEAT_RATE_MS 90u

typedef struct {
    uint32_t held;        /* bit per tv_button */
    tv_button repeat_btn; /* button being repeated, or TV_BTN_NONE */
    uint32_t next_ms;     /* time of the next repeat */
} tv_pad_state;

void tv_pad_init(tv_pad_state *s);

/* Records a press or release at time now_ms. */
void tv_pad_set(tv_pad_state *s, tv_button b, int down, uint32_t now_ms);

/* 1 while the button is held. */
int tv_pad_held(const tv_pad_state *s, tv_button b);

/* Call once per frame. Returns the button to act on again if a repeat is
 * due at now_ms, else TV_BTN_NONE. At most one repeat per call. */
tv_button tv_pad_repeat(tv_pad_state *s, uint32_t now_ms);

#endif
