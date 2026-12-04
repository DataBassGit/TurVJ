/* control.c - see control.h. */
#include "control.h"

#include "slice.h"

#include <string.h>

static const char *const KIND_NAMES[TV_CTL_KIND_COUNT] = {
    "none",  "trigger", "column",   "clear",     "bypass",     "fx",     "blend",    "xition",
    "side",  "select",  "blackout", "freeze",    "tap",        "accent", "bpmreset", "slicelayer",
    "slice", "opacity", "master",   "crossfade", "transition", "param"};

int tv_ctl_is_continuous(tv_ctl_kind k)
{
    return k == TV_CTL_OPACITY || k == TV_CTL_MASTER || k == TV_CTL_CROSSFADE || k == TV_CTL_TRANSITION ||
           k == TV_CTL_PARAM;
}

const char *tv_ctl_kind_name(tv_ctl_kind k)
{
    return k >= 0 && k < TV_CTL_KIND_COUNT ? KIND_NAMES[k] : "none";
}

tv_ctl_kind tv_ctl_kind_from_name(const char *name)
{
    for (int i = 0; i < TV_CTL_KIND_COUNT; i++) {
        if (strcmp(name, KIND_NAMES[i]) == 0) {
            return (tv_ctl_kind)i;
        }
    }
    return TV_CTL_NONE;
}

void tv_control_init(tv_control *c, tv_deck *deck, tv_tempo *tempo)
{
    c->deck = deck;
    c->tempo = tempo;
    c->selected_layer = 0;
    c->freeze_changed = 0;
    c->accents_off = 0;
    c->column_offset = 0;
}

static int layer_ok(int l)
{
    return l >= 0 && l < TV_LAYERS;
}

float *tv_control_focus(tv_deck *deck, int layer, int *is_effect, const char **name)
{
    if (!layer_ok(layer)) {
        return NULL;
    }
    tv_layer *l = &deck->layers[layer];
    if (l->active >= 0 && l->slots[l->active].kind == TV_SLOT_SOURCE) {
        if (is_effect) {
            *is_effect = 0;
        }
        if (name) {
            *name = l->slots[l->active].name;
        }
        return l->slots[l->active].params;
    }
    for (int i = 0; i < TV_LAYER_FX; i++) {
        if (l->fx[i].name[0]) {
            if (is_effect) {
                *is_effect = 1;
            }
            if (name) {
                *name = l->fx[i].name;
            }
            return l->fx[i].params;
        }
    }
    return NULL;
}

int tv_control_apply(tv_control *c, const tv_ctl *ctl, float value, double now)
{
    tv_deck *d = c->deck;
    int a = ctl->a, b = ctl->b;
    if (!(value >= 0.0f)) { /* also catches NaN */
        value = 0.0f;
    } else if (value > 1.0f) {
        value = 1.0f;
    }
    if (ctl->kind == TV_CTL_SLICE) {
        int div = tv_slice_div(a);
        if (!div || (value > 0.0f ? d->slice == div : d->slice != div)) {
            return 0; /* no such note; already on; or the release of one that is no longer in force */
        }
        d->slice = value > 0.0f ? div : 0;
        return 1;
    }
    if (!tv_ctl_is_continuous(ctl->kind) && value <= 0.0f) {
        return 0; /* button released */
    }
    switch (ctl->kind) {
    case TV_CTL_TRIGGER:
        return tv_deck_trigger(d, a, b, now);
    case TV_CTL_TRIGGER_COLUMN:
        return tv_deck_trigger_column(d, a, now) > 0;
    case TV_CTL_CLEAR_LAYER:
        if (!layer_ok(a) || d->layers[a].active < 0) {
            return 0;
        }
        tv_deck_clear_layer(d, a, now);
        return 1;
    case TV_CTL_BYPASS:
        if (!layer_ok(a)) {
            return 0;
        }
        d->layers[a].bypass = !d->layers[a].bypass;
        return 1;
    case TV_CTL_FX_TOGGLE: {
        tv_fx *f = NULL;
        if (a == -1 && b >= 0 && b < TV_MASTER_FX) {
            f = &d->master_fx[b];
        } else if (layer_ok(a) && b >= 0 && b < TV_LAYER_FX) {
            f = &d->layers[a].fx[b];
        }
        if (!f || !f->name[0]) {
            return 0; /* nothing assigned: nothing to switch */
        }
        f->enabled = !f->enabled;
        return 1;
    }
    case TV_CTL_BLEND_STEP:
        if (!layer_ok(a)) {
            return 0;
        }
        tv_deck_cycle_blend(d, a, b);
        return 1;
    case TV_CTL_XITION_STEP:
        if (!layer_ok(a)) {
            return 0;
        }
        tv_deck_set_xition(d, a, ((int)d->layers[a].xition + (b > 0 ? 1 : TV_XITION_COUNT - 1)) % TV_XITION_COUNT);
        return 1;
    case TV_CTL_SIDE:
        if (!layer_ok(a) || (b != TV_XFADE_A && b != TV_XFADE_B)) {
            return 0;
        }
        d->layers[a].side = d->layers[a].side == (tv_xfade_side)b ? TV_XFADE_NONE : (tv_xfade_side)b;
        return 1;
    case TV_CTL_SELECT_LAYER:
        if (!layer_ok(a)) {
            return 0;
        }
        c->selected_layer = a;
        return 1;
    case TV_CTL_BLACKOUT:
        d->blackout = !d->blackout;
        return 1;
    case TV_CTL_SLICE_LAYER:
        if (!layer_ok(a)) {
            return 0;
        }
        d->slice_layers ^= 1 << a;
        return 1;
    case TV_CTL_FREEZE:
        d->freeze = !d->freeze;
        c->freeze_changed = 1;
        return 1;
    case TV_CTL_TAP:
        if (tv_tempo_tap(c->tempo, now)) {
            tv_deck_set_bpm(d, (float)c->tempo->bpm);
            return 1;
        }
        return 0;
    case TV_CTL_ACCENT:
        c->accents_off = !c->accents_off;
        return 1;
    case TV_CTL_BPM_RESET:
        tv_tempo_set_bpm(c->tempo, TV_DEFAULT_BPM, now);
        tv_deck_set_bpm(d, (float)TV_DEFAULT_BPM);
        return 1;
    case TV_CTL_OPACITY:
        if (!layer_ok(a)) {
            return 0;
        }
        tv_deck_set_opacity(d, a, value);
        return 1;
    case TV_CTL_MASTER:
        tv_deck_set_master(d, value);
        return 1;
    case TV_CTL_CROSSFADE:
        tv_deck_set_crossfade(d, value);
        return 1;
    case TV_CTL_TRANSITION:
        if (!layer_ok(a)) {
            return 0;
        }
        tv_deck_set_transition(d, a, value * 5.0f);
        return 1;
    case TV_CTL_PARAM: {
        float *p = tv_control_focus(d, c->selected_layer, NULL, NULL);
        if (!p || a < 0 || a >= TV_FX_PARAMS) {
            return 0;
        }
        p[a] = value;
        return 1;
    }
    default:
        return 0;
    }
}

double tv_control_shader_beat(const tv_control *c, double now)
{
    return c->accents_off ? 0.9999 : tv_tempo_beat(c->tempo, now);
}
