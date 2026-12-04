/* control.h - every action a performer can take, as data, and its effect.
 *
 * The panel UI, the MIDI controller and (later) anything else drive TurVJ
 * through the same small vocabulary: a tv_ctl names what is being operated
 * ("opacity of layer 2", "trigger layer 1 column 5", "parameter 3 of the
 * selected layer") and tv_control_apply() carries it out on the composition.
 * One path for all inputs means MIDI learn can bind anything the pad can do.
 *
 * Pure C, no I/O: unit-tested (tests/test_control.c).
 */
#ifndef TV_CONTROL_H
#define TV_CONTROL_H

#include "deck.h"
#include "tempo.h"

typedef enum {
    TV_CTL_NONE = 0,
    /* buttons: act when the value goes from 0 to non-zero */
    TV_CTL_TRIGGER,        /* a = layer, b = column */
    TV_CTL_TRIGGER_COLUMN, /* a = column */
    TV_CTL_CLEAR_LAYER,    /* a = layer */
    TV_CTL_BYPASS,         /* a = layer: toggle */
    TV_CTL_FX_TOGGLE,      /* a = layer (-1 = master), b = effect index */
    TV_CTL_BLEND_STEP,     /* a = layer, b = +1 / -1 */
    TV_CTL_XITION_STEP,    /* a = layer, b = +1 / -1: next / previous transition kind, wrapping */
    TV_CTL_SIDE,           /* a = layer, b = tv_xfade_side: toggles between it and none */
    TV_CTL_SELECT_LAYER,   /* a = layer: which layer the parameter controls address */
    TV_CTL_BLACKOUT,       /* toggle */
    TV_CTL_FREEZE,         /* toggle */
    TV_CTL_TAP,            /* tap tempo */
    TV_CTL_ACCENT,         /* toggle: shaders follow the beat, or ignore it */
    TV_CTL_BPM_RESET,      /* tempo back to 120 BPM (beat position kept) */
    TV_CTL_SLICE_LAYER,    /* a = layer: toggle whether the beat slicer covers it */
    /* held: on while the value is above 0, off again when it returns to 0 */
    TV_CTL_SLICE, /* a = step 0..5 (1/1 .. 1/32): the beat slicer repeats that note while held */
    /* continuous: value 0..1 is the new position */
    TV_CTL_OPACITY, /* a = layer */
    TV_CTL_MASTER,
    TV_CTL_CROSSFADE,
    TV_CTL_TRANSITION, /* a = layer: 0..1 maps to 0..5 s */
    TV_CTL_PARAM,      /* a = parameter index 0..7 of the selected layer's focus */
    TV_CTL_KIND_COUNT
} tv_ctl_kind;

typedef struct {
    tv_ctl_kind kind;
    int a, b;
} tv_ctl;

/* 1 for kinds that take a continuous value, 0 for buttons. */
int tv_ctl_is_continuous(tv_ctl_kind k);

/* Short stable name of a kind for mapping files ("trigger", "opacity" ...),
 * and the reverse (TV_CTL_NONE if unknown). */
const char *tv_ctl_kind_name(tv_ctl_kind k);
tv_ctl_kind tv_ctl_kind_from_name(const char *name);

typedef struct {
    tv_deck *deck;
    tv_tempo *tempo;
    int selected_layer; /* layer addressed by TV_CTL_PARAM */
    int freeze_changed; /* set to 1 when freeze was toggled (the caller owns engine time) */
    int accents_off;    /* 1: shaders get a constant beat, so nothing pulses or steps with the tempo */
    /* The grid can be wider than a controller's 8 pads: this is the column the
     * first pad stands for (the panel sets it to the first column it shows).
     * MIDI adds it to the column of a trigger; tv_control_apply() does not. */
    int column_offset;
} tv_control;

void tv_control_init(tv_control *c, tv_deck *deck, tv_tempo *tempo);

/* What the parameter controls of a layer address: the generator in its
 * active slot if there is one, otherwise its first effect that has a shader
 * assigned. Returns the array of TV_FX_PARAMS stored values, or NULL if the
 * layer has neither. *is_effect (may be NULL) tells which; *name (may be NULL)
 * receives the shader file name. */
float *tv_control_focus(tv_deck *deck, int layer, int *is_effect, const char **name);

/* Carries out one action. `value` is 0..1 for continuous kinds; for buttons
 * any value above 0 means "pressed" and 0 ("released") is ignored. `now` is
 * the monotonic time in seconds. A held kind (TV_CTL_SLICE) takes both: above
 * 0 starts it, 0 ends it - but only if it is still the one in force, so with
 * two held at once the release of the first leaves the second on.
 * Returns 1 if anything changed. Indices out
 * of range are ignored. */
int tv_control_apply(tv_control *c, const tv_ctl *ctl, float value, double now);

/* The beat value to give the shaders: the real beat, or with accents off a
 * constant just before a beat, where `1 - fract(beat)` pulses are at rest. */
double tv_control_shader_beat(const tv_control *c, double now);

#define TV_DEFAULT_BPM 120.0

#endif
