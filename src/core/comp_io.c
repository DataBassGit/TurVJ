/* comp_io.c - see comp_io.h. */
#include "comp_io.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FORMAT_VERSION 1

static int emit(char *out, size_t cap, size_t *n, const char *fmt, ...) __attribute__((format(printf, 4, 5)));

static int emit(char *out, size_t cap, size_t *n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(out + *n, cap - *n, fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= cap - *n) {
        return 0;
    }
    *n += (size_t)w;
    return 1;
}

/* Writes the parameter list as one token: "v,v,v,..." (no spaces). */
static int emit_params(char *out, size_t cap, size_t *n, const float *p)
{
    for (int i = 0; i < TV_FX_PARAMS; i++) {
        /* Unset parameters are written as -1 so the list stays positional. */
        if (!emit(out, cap, n, i ? ",%.3f" : "%.3f", p[i] < 0.0f ? -1.0 : (double)p[i])) {
            return 0;
        }
    }
    return 1;
}

size_t tv_comp_write(const tv_deck *d, char *out, size_t cap)
{
    size_t n = 0;
    if (cap == 0) {
        return 0;
    }
    int ok = emit(out, cap, &n, "turvj %d\nmaster %.3f\ncrossfade %.3f\nbpm %.2f\ncolumns %d\n", FORMAT_VERSION,
                  (double)d->master, (double)d->crossfade, (double)d->bpm, d->columns);
    if (ok && d->slice_layers != (1 << TV_LAYERS) - 1) {
        ok = emit(out, cap, &n, "slicelayers %d\n", d->slice_layers);
    }
    for (int i = 0; ok && i < TV_MASTER_FX; i++) {
        const tv_fx *f = &d->master_fx[i];
        if (f->name[0]) {
            ok = emit(out, cap, &n, "masterfx %d %d ", i, f->enabled) && emit_params(out, cap, &n, f->params) &&
                 emit(out, cap, &n, " %s\n", f->name);
        }
    }
    for (int li = 0; ok && li < TV_LAYERS; li++) {
        const tv_layer *l = &d->layers[li];
        ok = emit(out, cap, &n, "layer %d %.3f %d %d %.2f %d\n", li, (double)l->opacity, (int)l->blend, (int)l->side,
                  (double)l->transition, l->bypass);
        if (ok && l->xition != TV_XITION_FADE) {
            ok = emit(out, cap, &n, "xition %d %s\n", li, tv_xition_id(l->xition));
        }
        for (int i = 0; ok && i < TV_LAYER_FX; i++) {
            const tv_fx *f = &l->fx[i];
            if (f->name[0]) {
                ok = emit(out, cap, &n, "fx %d %d %d ", li, i, f->enabled) && emit_params(out, cap, &n, f->params) &&
                     emit(out, cap, &n, " %s\n", f->name);
            }
        }
        for (int c = 0; ok && c < d->columns; c++) {
            const tv_slot *s = &l->slots[c];
            if (s->kind != TV_SLOT_EMPTY) {
                ok = emit(out, cap, &n, "slot %d %d %s ", li, c, s->kind == TV_SLOT_CLIP ? "clip" : "source") &&
                     emit_params(out, cap, &n, s->params) && emit(out, cap, &n, " %s\n", s->name);
                if (ok && s->text[0]) {
                    ok = emit(out, cap, &n, "text %d %d %s\n", li, c, s->text);
                }
            }
        }
    }
    return ok ? n : 0;
}

/* Reads a "v,v,v" token into out[TV_FX_PARAMS]. Values are clamped to 0..1;
 * negative, missing or unreadable entries become TV_PARAM_DEFAULT. Extra
 * entries are ignored. */
static void parse_params(const char *token, float *out)
{
    const char *p = token;
    for (int i = 0; i < TV_FX_PARAMS; i++) {
        out[i] = TV_PARAM_DEFAULT;
        if (!p || !*p) {
            continue;
        }
        char *end;
        double v = strtod(p, &end);
        if (end != p && v >= 0.0) {
            out[i] = v > 1.0 ? 1.0f : (float)v;
        }
        p = strchr(p, ',');
        if (p) {
            p++;
        }
    }
}

/* Copies the rest of the line after `skip` characters into name. */
static void take_name(const char *line, int skip, char *name, size_t cap)
{
    const char *p = line + skip;
    while (*p == ' ') {
        p++;
    }
    size_t n = 0;
    while (p[n] && p[n] != '\n' && p[n] != '\r' && n + 1 < cap) {
        name[n] = p[n];
        n++;
    }
    name[n] = 0;
}

int tv_comp_parse(const char *text, tv_deck *d, char *err, size_t err_len)
{
    int version = 0;
    tv_deck_init(d);
    if (sscanf(text, "turvj %d", &version) != 1 || version < 1 || version > FORMAT_VERSION) {
        if (err && err_len) {
            snprintf(err, err_len, "%s",
                     version > FORMAT_VERSION ? "composition is from a newer TurVJ" : "not a TurVJ composition");
        }
        return -1;
    }
    const char *line = text;
    while (line && *line) {
        const char *eol = strchr(line, '\n');
        int a = 0, b = 0, en = 0, by = 0, skip = 0;
        double v[2] = {0, 0};
        char kind[8], params[128], kind_id[24];
        if (sscanf(line, "master %lf", &v[0]) == 1) {
            tv_deck_set_master(d, (float)v[0]);
        } else if (sscanf(line, "crossfade %lf", &v[0]) == 1) {
            tv_deck_set_crossfade(d, (float)v[0]);
        } else if (sscanf(line, "bpm %lf", &v[0]) == 1) {
            tv_deck_set_bpm(d, (float)v[0]);
        } else if (sscanf(line, "columns %d", &a) == 1) {
            tv_deck_want_columns(d, a);
        } else if (sscanf(line, "slicelayers %d", &a) == 1) {
            d->slice_layers = a & ((1 << TV_LAYERS) - 1);
        } else if (sscanf(line, "masterfx %d %d %127s%n", &a, &en, params, &skip) == 3) {
            if (a >= 0 && a < TV_MASTER_FX) {
                tv_fx *f = &d->master_fx[a];
                f->enabled = en != 0;
                parse_params(params, f->params);
                take_name(line, skip, f->name, sizeof f->name);
            }
        } else if (sscanf(line, "layer %d %lf %d %d %lf %d", &a, &v[0], &b, &en, &v[1], &by) == 6) {
            if (a >= 0 && a < TV_LAYERS) {
                tv_layer *l = &d->layers[a];
                tv_deck_set_opacity(d, a, (float)v[0]);
                l->blend = b >= 0 && b < TV_BLEND_COUNT ? (tv_blend)b : TV_BLEND_ALPHA;
                l->side = en >= 0 && en <= TV_XFADE_B ? (tv_xfade_side)en : TV_XFADE_NONE;
                tv_deck_set_transition(d, a, (float)v[1]);
                l->bypass = by != 0;
            }
        } else if (sscanf(line, "xition %d %23s", &a, kind_id) == 2) {
            tv_deck_set_xition(d, a, tv_xition_from_id(kind_id));
        } else if (sscanf(line, "fx %d %d %d %127s%n", &a, &b, &en, params, &skip) == 4) {
            if (a >= 0 && a < TV_LAYERS && b >= 0 && b < TV_LAYER_FX) {
                tv_fx *f = &d->layers[a].fx[b];
                f->enabled = en != 0;
                parse_params(params, f->params);
                take_name(line, skip, f->name, sizeof f->name);
            }
        } else if (sscanf(line, "slot %d %d %7s %127s%n", &a, &b, kind, params, &skip) == 4) {
            char name[TV_NAME_LEN];
            take_name(line, skip, name, sizeof name);
            tv_slot_kind k = TV_SLOT_EMPTY;
            if (!strcmp(kind, "clip")) {
                k = TV_SLOT_CLIP;
            } else if (!strcmp(kind, "source")) {
                k = TV_SLOT_SOURCE;
            }
            if (a >= 0 && a < TV_LAYERS && b >= 0 && b < TV_COLUMNS && k != TV_SLOT_EMPTY && name[0]) {
                tv_deck_want_columns(d, b + 1); /* a slot beyond the stated width widens the grid */
                tv_deck_set_slot(d, a, b, k, name);
                parse_params(params, d->layers[a].slots[b].params);
            }
        } else if (sscanf(line, "text %d %d%n", &a, &b, &skip) == 2) {
            char said[TV_TEXT_LEN];
            take_name(line, skip, said, sizeof said);
            if (a >= 0 && a < TV_LAYERS && b >= 0 && b < d->columns && d->layers[a].slots[b].kind != TV_SLOT_EMPTY) {
                tv_deck_set_text(d, a, b, said);
            }
        }
        line = eol ? eol + 1 : NULL;
    }
    return 0;
}
