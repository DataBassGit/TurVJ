/* remote.c - see remote.h. */
#include "remote.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- commands --------------------------------------------------------- */

/* Copies the rest of the line (trimmed, at most cap-1 bytes) into out. */
static void rest_of_line(const char *p, char *out, size_t cap)
{
    while (*p == ' ') {
        p++;
    }
    size_t n = 0;
    while (p[n] && p[n] != '\n' && p[n] != '\r' && n + 1 < cap) {
        out[n] = p[n];
        n++;
    }
    while (n > 0 && out[n - 1] == ' ') {
        n--;
    }
    out[n] = 0;
}

/* A file name from the network must stay inside its folder. */
static int safe_name(const char *name)
{
    return name[0] && !strchr(name, '/') && !strchr(name, '\\') && strcmp(name, "..") != 0 && name[0] != '.';
}

/* A clip may also sit one folder deep in the clip folder: "folder/file". */
static int safe_clip_name(const char *name)
{
    const char *slash = strchr(name, '/');
    if (!slash) {
        return safe_name(name);
    }
    return name[0] != '.' && slash != name && !strchr(name, '\\') && safe_name(slash + 1);
}

static int layer_ok(int l)
{
    return l >= 0 && l < TV_LAYERS;
}

static int apply_cue(tv_remote *r, const char *p, double now)
{
    tv_cues *c = r->cues;
    tv_deck *d = r->ctl->deck;
    tv_cue q;
    int i, j, used = 0, fire = -1;
    if (strncmp(p, "add ", 4) == 0) {
        return tv_cue_parse_fields(p + 4, &q) && tv_cues_add(c, &q) >= 0;
    }
    if (sscanf(p, "set %d %n", &i, &used) == 1 && used > 0) {
        return tv_cue_parse_fields(p + used, &q) && tv_cues_set(c, i, &q) >= 0;
    }
    if (sscanf(p, "del %d", &i) == 1) {
        return tv_cues_del(c, i) >= 0;
    }
    if (sscanf(p, "move %d %d", &i, &j) == 2) {
        return tv_cues_move(c, i, j) >= 0;
    }
    if (sscanf(p, "loop %d", &i) == 1) {
        c->loop = i != 0;
        return 1;
    }
    if (sscanf(p, "go %d", &i) == 1) {
        if (i < 0 || i >= c->count) {
            return 0;
        }
        fire = tv_cues_go(c, i, now);
    } else if (strncmp(p, "play", 4) == 0) {
        fire = tv_cues_play(c, now);
    } else if (strncmp(p, "next", 4) == 0) {
        fire = tv_cues_next(c, now);
    } else if (strncmp(p, "prev", 4) == 0) {
        fire = tv_cues_prev(c, now);
    } else if (strncmp(p, "stop", 4) == 0) {
        tv_cues_stop(c);
    } else {
        return 0;
    }
    if (fire >= 0) {
        tv_cues_apply(c, fire, d, now);
    }
    return 1;
}

int tv_remote_apply(tv_remote *r, const char *line, double now)
{
    tv_deck *d = r->ctl->deck;
    char word[24], name[TV_NAME_LEN];
    int a, b, idx, used = 0;
    double v;
    while (*line == ' ') {
        line++;
    }
    if (!strncmp(line, "columns add", 11)) {
        return tv_deck_add_column(d) >= 0;
    }
    if (!strncmp(line, "columns remove", 14)) {
        return tv_deck_remove_column(d);
    }
    if (sscanf(line, "ctl %23s %d %d %lf", word, &a, &b, &v) == 4) {
        tv_ctl ctl = {tv_ctl_kind_from_name(word), a, b};
        if (ctl.kind == TV_CTL_NONE) {
            return 0;
        }
        tv_control_apply(r->ctl, &ctl, (float)v, now);
        return 1;
    }
    if (sscanf(line, "slot %d %d %23s%n", &a, &b, word, &used) == 3) {
        if (!layer_ok(a) || b < 0 || b >= d->columns) {
            return 0;
        }
        tv_slot_kind kind;
        if (!strcmp(word, "empty")) {
            kind = TV_SLOT_EMPTY;
        } else if (!strcmp(word, "clip")) {
            kind = TV_SLOT_CLIP;
        } else if (!strcmp(word, "source")) {
            kind = TV_SLOT_SOURCE;
        } else {
            return 0;
        }
        rest_of_line(line + used, name, sizeof name);
        if (kind != TV_SLOT_EMPTY && !(kind == TV_SLOT_CLIP ? safe_clip_name(name) : safe_name(name))) {
            return 0;
        }
        int was_active = d->layers[a].active == b;
        tv_deck_set_slot(d, a, b, kind, name);
        if (was_active) {
            /* The slot on air was replaced: play the new content, or stop. */
            if (kind == TV_SLOT_EMPTY) {
                tv_deck_clear_layer(d, a, now);
            } else {
                tv_deck_trigger(d, a, b, now);
            }
        }
        return 1;
    }
    if (sscanf(line, "text %d %d%n", &a, &b, &used) == 2 && used > 0) {
        char text[TV_TEXT_LEN];
        if (!layer_ok(a) || b < 0 || b >= d->columns || d->layers[a].slots[b].kind == TV_SLOT_EMPTY) {
            return 0;
        }
        rest_of_line(line + used, text, sizeof text);
        tv_deck_set_text(d, a, b, text);
        return 1;
    }
    if (sscanf(line, "fx %d %d %n", &a, &idx, &used) == 2 && used > 0) {
        tv_fx *f = NULL;
        if (a == -1 && idx >= 0 && idx < TV_MASTER_FX) {
            f = &d->master_fx[idx];
        } else if (layer_ok(a) && idx >= 0 && idx < TV_LAYER_FX) {
            f = &d->layers[a].fx[idx];
        }
        rest_of_line(line + used, name, sizeof name);
        if (!f || !name[0]) {
            return 0;
        }
        if (!strcmp(name, "none")) {
            name[0] = 0;
        } else if (!safe_name(name)) {
            return 0;
        }
        snprintf(f->name, sizeof f->name, "%s", name);
        f->enabled = name[0] != 0;
        for (int i = 0; i < TV_FX_PARAMS; i++) {
            f->params[i] = TV_PARAM_DEFAULT;
        }
        return 1;
    }
    if (sscanf(line, "param %23s %d %d %d %lf", word, &a, &idx, &b, &v) == 5) {
        float *p = NULL;
        if (b < 0 || b >= TV_FX_PARAMS) {
            return 0;
        }
        if (!strcmp(word, "slot") && layer_ok(a) && idx >= 0 && idx < d->columns) {
            p = d->layers[a].slots[idx].params;
        } else if (!strcmp(word, "fx") && layer_ok(a) && idx >= 0 && idx < TV_LAYER_FX) {
            p = d->layers[a].fx[idx].params;
        } else if (!strcmp(word, "mfx") && idx >= 0 && idx < TV_MASTER_FX) {
            p = d->master_fx[idx].params;
        }
        if (!p) {
            return 0;
        }
        p[b] = !(v >= 0.0) ? TV_PARAM_DEFAULT : v > 1.0 ? 1.0f : (float)v; /* NaN is "default" too */
        return 1;
    }
    if (sscanf(line, "xition %d %23s", &a, word) == 2) {
        if (!layer_ok(a)) {
            return 0;
        }
        tv_deck_set_xition(d, a, tv_xition_from_id(word));
        return 1;
    }
    if (strncmp(line, "cue ", 4) == 0) {
        return apply_cue(r, line + 4, now);
    }
    if (strncmp(line, "tap", 3) == 0 && (line[3] == 0 || line[3] == ' ' || line[3] == '\r')) {
        tv_ctl ctl = {TV_CTL_TAP, 0, 0};
        tv_control_apply(r->ctl, &ctl, 1.0f, now);
        return 1;
    }
    if (strncmp(line, "save", 4) == 0 && (line[4] == 0 || line[4] == ' ' || line[4] == '\r')) {
        r->want_save = 1;
        return 1;
    }
    return 0;
}

/* ---- JSON ------------------------------------------------------------- */

size_t tv_json_string(char *out, size_t cap, size_t n, const char *s)
{
    if (!s) {
        s = "";
    }
    if (n + 2 >= cap) {
        return 0;
    }
    out[n++] = '"';
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (n + 8 >= cap) {
            return 0;
        }
        if (*p == '"' || *p == '\\') {
            out[n++] = '\\';
            out[n++] = (char)*p;
        } else if (*p < 0x20) {
            n += (size_t)snprintf(out + n, cap - n, "\\u%04x", *p);
        } else {
            out[n++] = (char)*p; /* UTF-8 passes through */
        }
    }
    out[n++] = '"';
    out[n] = 0;
    return n;
}

typedef struct {
    char *out;
    size_t cap, n;
    int ok;
} writer;

static void put(writer *w, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

static void put(writer *w, const char *fmt, ...)
{
    if (!w->ok) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    int k = vsnprintf(w->out + w->n, w->cap - w->n, fmt, ap);
    va_end(ap);
    if (k < 0 || (size_t)k >= w->cap - w->n) {
        w->ok = 0;
        return;
    }
    w->n += (size_t)k;
}

static void put_str(writer *w, const char *s)
{
    if (!w->ok) {
        return;
    }
    size_t n = tv_json_string(w->out, w->cap, w->n, s);
    if (n == 0) {
        w->ok = 0;
    } else {
        w->n = n;
    }
}

static void put_params(writer *w, const float *p)
{
    put(w, "\"p\":[");
    for (int i = 0; i < TV_FX_PARAMS; i++) {
        put(w, i ? ",%.3f" : "%.3f", p[i] < 0.0f ? -1.0 : (double)p[i]);
    }
    put(w, "]");
}

static void put_fx(writer *w, const tv_fx *f)
{
    put(w, "{\"name\":");
    put_str(w, f->name);
    put(w, ",\"on\":%d,", f->enabled ? 1 : 0);
    put_params(w, f->params);
    put(w, "}");
}

size_t tv_remote_state_json(const tv_remote *r, const tv_remote_extra *x, double now, char *out, size_t cap)
{
    const tv_deck *d = r->ctl->deck;
    const tv_cues *c = r->cues;
    writer w = {out, cap, 0, cap > 0};
    put(&w,
        "{\"bpm\":%.2f,\"beat\":%.3f,\"master\":%.3f,\"crossfade\":%.3f,\"blackout\":%d,\"freeze\":%d,\"accent\":%d,"
        "\"slice\":%d,\"slicelayers\":%d,",
        r->ctl->tempo->bpm, tv_tempo_beat(r->ctl->tempo, now), (double)d->master, (double)d->crossfade,
        d->blackout ? 1 : 0, d->freeze ? 1 : 0, r->ctl->accents_off ? 0 : 1, d->slice, d->slice_layers);
    put(&w, "\"fps\":%.1f,\"selected\":%d,\"librev\":%d,\"columns\":%d,\"output\":", x->fps, r->ctl->selected_layer,
        x->librev, d->columns);
    put_str(&w, x->output);
    put(&w, ",\"masterfx\":[");
    for (int i = 0; i < TV_MASTER_FX; i++) {
        put(&w, i ? "," : "");
        put_fx(&w, &d->master_fx[i]);
    }
    put(&w, "],\"layers\":[");
    for (int l = 0; l < TV_LAYERS; l++) {
        const tv_layer *ly = &d->layers[l];
        put(&w,
            "%s{\"opacity\":%.3f,\"blend\":%d,\"side\":%d,\"transition\":%.2f,\"xition\":\"%s\",\"bypass\":%d,"
            "\"active\":%d,\"error\":",
            l ? "," : "", (double)ly->opacity, (int)ly->blend, (int)ly->side, (double)ly->transition,
            tv_xition_id(ly->xition), ly->bypass ? 1 : 0, ly->active);
        put_str(&w, x->layer_error[l]);
        put(&w, ",\"fx\":[");
        for (int i = 0; i < TV_LAYER_FX; i++) {
            put(&w, i ? "," : "");
            put_fx(&w, &ly->fx[i]);
        }
        put(&w, "],\"slots\":[");
        for (int s = 0; s < d->columns; s++) {
            put(&w, "%s{\"kind\":%d,\"name\":", s ? "," : "", (int)ly->slots[s].kind);
            put_str(&w, ly->slots[s].name);
            if (ly->slots[s].text[0]) {
                put(&w, ",\"text\":");
                put_str(&w, ly->slots[s].text);
            }
            put(&w, ",");
            put_params(&w, ly->slots[s].params);
            put(&w, "}");
        }
        put(&w, "]}");
    }
    put(&w, "],\"cues\":{\"running\":%d,\"index\":%d,\"loop\":%d,\"elapsed\":%.2f,\"list\":[", c->running, c->index,
        c->loop, c->index >= 0 ? now - c->started : 0.0);
    for (int i = 0; i < c->count; i++) {
        const tv_cue *q = &c->list[i];
        put(&w, "%s{\"name\":", i ? "," : "");
        put_str(&w, q->name);
        put(&w, ",\"dur\":%.2f,\"unit\":\"%c\",\"cols\":[", (double)q->duration, q->in_beats ? 'b' : 's');
        for (int l = 0; l < TV_LAYERS; l++) {
            put(&w, l ? ",%d" : "%d", q->cols[l]);
        }
        put(&w, "]}");
    }
    put(&w, "]}}");
    return w.ok ? w.n : 0;
}
