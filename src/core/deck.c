/* deck.c - see deck.h. */
#include "deck.h"

#include <stdio.h>
#include <string.h>

static float clampf(float v, float lo, float hi)
{
    return v >= lo ? (v <= hi ? v : hi) : lo; /* NaN fails the first test and lands on lo */
}

static int layer_ok(int layer)
{
    return layer >= 0 && layer < TV_LAYERS;
}

const char *tv_blend_name(tv_blend b)
{
    static const char *const names[TV_BLEND_COUNT] = {"Alpha",     "Add",    "Screen", "Multiply",  "Subtract",
                                                      "Lighten",   "Darken", "Diff",   "Luma key",  "Chroma key"};
    return b >= 0 && b < TV_BLEND_COUNT ? names[b] : "?";
}

const char *tv_xition_name(tv_xition x)
{
    static const char *const names[TV_XITION_COUNT] = {"fade",     "wipe",   "vertical", "diagonal", "iris",   "clock",
                                                       "blinds",   "checker", "noise",  "blocks", "glitch", "to black"};
    return x >= 0 && x < TV_XITION_COUNT ? names[x] : "?";
}

static const char *const XITION_IDS[TV_XITION_COUNT] = {"fade",   "wipe",    "wipev",    "diagonal", "iris",   "clock",
                                                        "blinds", "checker", "dissolve", "blocks",   "glitch", "dip"};

const char *tv_xition_id(tv_xition x)
{
    return x >= 0 && x < TV_XITION_COUNT ? XITION_IDS[x] : "fade";
}

int tv_xition_from_id(const char *id)
{
    if (!id) {
        return TV_XITION_FADE;
    }
    for (int i = 0; i < TV_XITION_COUNT; i++) {
        if (strcmp(id, XITION_IDS[i]) == 0) {
            return i;
        }
    }
    return TV_XITION_FADE;
}

void tv_deck_set_xition(tv_deck *d, int layer, int kind)
{
    if (layer_ok(layer)) {
        d->layers[layer].xition = kind >= 0 && kind < TV_XITION_COUNT ? (tv_xition)kind : TV_XITION_FADE;
    }
}

void tv_deck_init(tv_deck *d)
{
    memset(d, 0, sizeof *d);
    for (int i = 0; i < TV_LAYERS; i++) {
        tv_layer *l = &d->layers[i];
        l->active = -1;
        l->previous = -1;
        l->opacity = 1.0f;
        l->blend = TV_BLEND_ALPHA;
        l->transition = 0.5f;
        for (int f = 0; f < TV_LAYER_FX; f++) {
            for (int p = 0; p < TV_FX_PARAMS; p++) {
                l->fx[f].params[p] = TV_PARAM_DEFAULT;
            }
        }
    }
    for (int f = 0; f < TV_MASTER_FX; f++) {
        for (int p = 0; p < TV_FX_PARAMS; p++) {
            d->master_fx[f].params[p] = TV_PARAM_DEFAULT;
        }
    }
    d->columns = TV_COLUMNS_MIN;
    d->master = 1.0f;
    d->crossfade = 0.5f;
    d->bpm = 120.0f;
    d->slice_layers = (1 << TV_LAYERS) - 1;
}

int tv_deck_trigger(tv_deck *d, int layer, int column, double now)
{
    if (!layer_ok(layer) || column < 0 || column >= d->columns) {
        return 0;
    }
    tv_layer *l = &d->layers[layer];
    if (l->slots[column].kind == TV_SLOT_EMPTY) {
        return 0;
    }
    l->previous = l->active; /* may be -1, or the same column (restart) */
    l->active = column;
    l->trigger_time = now;
    l->serial++;
    return 1;
}

void tv_deck_clear_layer(tv_deck *d, int layer, double now)
{
    if (!layer_ok(layer)) {
        return;
    }
    tv_layer *l = &d->layers[layer];
    if (l->active < 0) {
        return;
    }
    l->previous = l->active;
    l->active = -1;
    l->trigger_time = now;
    l->serial++;
}

int tv_deck_trigger_column(tv_deck *d, int column, double now)
{
    int n = 0;
    if (column < 0 || column >= d->columns) {
        return 0;
    }
    for (int i = 0; i < TV_LAYERS; i++) {
        if (d->layers[i].slots[column].kind != TV_SLOT_EMPTY) {
            n += tv_deck_trigger(d, i, column, now);
        } else if (d->layers[i].active >= 0) {
            /* the column is the whole picture: a layer with nothing there fades out */
            tv_deck_clear_layer(d, i, now);
            n++;
        }
    }
    return n;
}

float tv_deck_transition_progress(const tv_deck *d, int layer, double now)
{
    if (!layer_ok(layer)) {
        return 1.0f;
    }
    const tv_layer *l = &d->layers[layer];
    if (l->previous < 0 || l->transition <= 0.0f) {
        return 1.0f;
    }
    double t = (now - l->trigger_time) / (double)l->transition;
    return t <= 0.0 ? 0.0f : t >= 1.0 ? 1.0f : (float)t;
}

void tv_deck_end_transition(tv_deck *d, int layer)
{
    if (layer_ok(layer)) {
        d->layers[layer].previous = -1;
    }
}

float tv_deck_layer_gain(const tv_deck *d, int layer)
{
    if (!layer_ok(layer)) {
        return 0.0f;
    }
    const tv_layer *l = &d->layers[layer];
    if (l->bypass) {
        return 0.0f;
    }
    /* Crossfader with full level in the middle: side A is at full level for
     * crossfade <= 0.5 and falls to 0 at 1; side B mirrors it. */
    float x = d->crossfade, g = 1.0f;
    if (l->side == TV_XFADE_A) {
        g = x <= 0.5f ? 1.0f : (1.0f - x) * 2.0f;
    } else if (l->side == TV_XFADE_B) {
        g = x >= 0.5f ? 1.0f : x * 2.0f;
    }
    return clampf(l->opacity * g, 0.0f, 1.0f);
}

void tv_deck_set_opacity(tv_deck *d, int layer, float v)
{
    if (layer_ok(layer)) {
        d->layers[layer].opacity = clampf(v, 0.0f, 1.0f);
    }
}

void tv_deck_set_master(tv_deck *d, float v)
{
    d->master = clampf(v, 0.0f, 1.0f);
}

void tv_deck_set_crossfade(tv_deck *d, float v)
{
    d->crossfade = clampf(v, 0.0f, 1.0f);
}

void tv_deck_set_transition(tv_deck *d, int layer, float seconds)
{
    if (layer_ok(layer)) {
        d->layers[layer].transition = clampf(seconds, 0.0f, 5.0f);
    }
}

void tv_deck_set_bpm(tv_deck *d, float bpm)
{
    d->bpm = clampf(bpm, 30.0f, 300.0f);
}

void tv_deck_cycle_blend(tv_deck *d, int layer, int dir)
{
    if (!layer_ok(layer)) {
        return;
    }
    int b = (int)d->layers[layer].blend + (dir > 0 ? 1 : -1);
    d->layers[layer].blend = (tv_blend)((b + TV_BLEND_COUNT) % TV_BLEND_COUNT);
}

void tv_deck_set_slot(tv_deck *d, int layer, int column, tv_slot_kind kind, const char *name)
{
    if (!layer_ok(layer) || column < 0 || column >= d->columns) {
        return;
    }
    tv_slot *s = &d->layers[layer].slots[column];
    memset(s, 0, sizeof *s);
    if (kind == TV_SLOT_EMPTY || !name || !name[0]) {
        return;
    }
    s->kind = kind;
    snprintf(s->name, sizeof s->name, "%s", name);
    for (int p = 0; p < TV_FX_PARAMS; p++) {
        s->params[p] = TV_PARAM_DEFAULT;
    }
}

void tv_deck_set_text(tv_deck *d, int layer, int column, const char *text)
{
    if (!layer_ok(layer) || column < 0 || column >= d->columns) {
        return;
    }
    if (!text) {
        text = "";
    }
    char *out = d->layers[layer].slots[column].text;
    size_t n = 0;
    while (text[n] && n + 1 < TV_TEXT_LEN) {
        out[n] = (unsigned char)text[n] < 0x20 ? ' ' : text[n];
        n++;
    }
    /* Do not leave half of a UTF-8 character at the cut. */
    while (n > 0 && text[n] && ((unsigned char)text[n] & 0xC0) == 0x80) {
        n--;
    }
    out[n] = 0;
}

int tv_deck_add_column(tv_deck *d)
{
    if (d->columns >= TV_COLUMNS) {
        return -1;
    }
    for (int i = 0; i < TV_LAYERS; i++) {
        memset(&d->layers[i].slots[d->columns], 0, sizeof d->layers[i].slots[0]);
    }
    return d->columns++;
}

int tv_deck_remove_column(tv_deck *d)
{
    if (d->columns <= TV_COLUMNS_MIN) {
        return 0;
    }
    for (int i = 0; i < TV_LAYERS; i++) {
        if (d->layers[i].slots[d->columns - 1].kind != TV_SLOT_EMPTY) {
            return 0;
        }
    }
    d->columns--;
    return 1;
}

void tv_deck_want_columns(tv_deck *d, int columns)
{
    if (columns > TV_COLUMNS) {
        columns = TV_COLUMNS;
    }
    if (columns > d->columns) {
        d->columns = columns;
    }
}
