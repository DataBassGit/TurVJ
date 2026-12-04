/* cues.c - see cues.h. */
#include "cues.h"

#include <stdio.h>
#include <string.h>

void tv_cues_init(tv_cues *c)
{
    memset(c, 0, sizeof *c);
    c->loop = 1;
    c->index = -1;
}

static void sanitise(tv_cue *q)
{
    if (!(q->duration >= 0.1f)) { /* also catches NaN */
        q->duration = 0.1f;
    } else if (q->duration > 3600.0f) {
        q->duration = 3600.0f;
    }
    q->in_beats = q->in_beats != 0;
    q->name[sizeof q->name - 1] = 0;
    for (char *p = q->name; *p; p++) {
        if (*p == '\n' || *p == '\r') {
            *p = ' ';
        }
    }
    for (int l = 0; l < TV_LAYERS; l++) {
        if (q->cols[l] != TV_CUE_STOP && (q->cols[l] < 0 || q->cols[l] >= TV_COLUMNS)) {
            q->cols[l] = TV_CUE_KEEP;
        }
    }
}

int tv_cues_add(tv_cues *c, const tv_cue *cue)
{
    if (c->count >= TV_CUES_MAX) {
        return -1;
    }
    c->list[c->count] = *cue;
    sanitise(&c->list[c->count]);
    return c->count++;
}

int tv_cues_set(tv_cues *c, int i, const tv_cue *cue)
{
    if (i < 0 || i >= c->count) {
        return -1;
    }
    c->list[i] = *cue;
    sanitise(&c->list[i]);
    return i;
}

int tv_cues_del(tv_cues *c, int i)
{
    if (i < 0 || i >= c->count) {
        return -1;
    }
    memmove(&c->list[i], &c->list[i + 1], (size_t)(c->count - i - 1) * sizeof c->list[0]);
    c->count--;
    if (c->index == i) {
        c->index = -1; /* the cue on air is gone; what plays stays on air */
        c->running = 0;
    } else if (c->index > i) {
        c->index--;
    }
    return i;
}

int tv_cues_move(tv_cues *c, int from, int to)
{
    if (from < 0 || from >= c->count || to < 0 || to >= c->count) {
        return -1;
    }
    if (from == to) {
        return to;
    }
    tv_cue moved = c->list[from];
    if (from < to) {
        memmove(&c->list[from], &c->list[from + 1], (size_t)(to - from) * sizeof c->list[0]);
    } else {
        memmove(&c->list[to + 1], &c->list[to], (size_t)(from - to) * sizeof c->list[0]);
    }
    c->list[to] = moved;
    if (c->index == from) {
        c->index = to;
    } else if (from < c->index && c->index <= to) {
        c->index--;
    } else if (to <= c->index && c->index < from) {
        c->index++;
    }
    return to;
}

int tv_cues_go(tv_cues *c, int i, double now)
{
    if (i < 0 || i >= c->count) {
        return -1;
    }
    c->index = i;
    c->started = now;
    return i;
}

int tv_cues_play(tv_cues *c, double now)
{
    if (c->count == 0) {
        return -1;
    }
    c->running = 1;
    return tv_cues_go(c, 0, now);
}

int tv_cues_next(tv_cues *c, double now)
{
    if (c->count == 0) {
        return -1;
    }
    int i = c->index + 1;
    if (i >= c->count) {
        if (!c->loop) {
            return -1;
        }
        i = 0;
    }
    return tv_cues_go(c, i, now);
}

int tv_cues_prev(tv_cues *c, double now)
{
    if (c->count == 0) {
        return -1;
    }
    int i = c->index - 1;
    if (i < 0) {
        if (!c->loop) {
            return -1;
        }
        i = c->count - 1;
    }
    return tv_cues_go(c, i, now);
}

void tv_cues_stop(tv_cues *c)
{
    c->running = 0;
}

double tv_cues_current_seconds(const tv_cues *c, double bpm)
{
    if (c->index < 0 || c->index >= c->count) {
        return 0.0;
    }
    const tv_cue *q = &c->list[c->index];
    if (q->in_beats) {
        return bpm > 1.0 ? (double)q->duration * 60.0 / bpm : (double)q->duration * 0.5;
    }
    return (double)q->duration;
}

int tv_cues_tick(tv_cues *c, double now, double bpm)
{
    if (!c->running || c->index < 0 || c->index >= c->count) {
        return -1;
    }
    if (now - c->started < tv_cues_current_seconds(c, bpm)) {
        return -1;
    }
    int i = c->index + 1;
    if (i >= c->count) {
        if (!c->loop) {
            c->running = 0;
            return -1;
        }
        i = 0;
    }
    return tv_cues_go(c, i, now);
}

int tv_cues_apply(const tv_cues *c, int i, tv_deck *d, double now)
{
    if (i < 0 || i >= c->count) {
        return 0;
    }
    int changed = 0;
    for (int l = 0; l < TV_LAYERS; l++) {
        int col = c->list[i].cols[l];
        if (col == TV_CUE_STOP) {
            if (d->layers[l].active >= 0) {
                tv_deck_clear_layer(d, l, now);
                changed++;
            }
        } else if (col >= 0 && d->layers[l].active != col) {
            /* A cue that names the column already on air lets it run on
             * instead of restarting it. */
            changed += tv_deck_trigger(d, l, col, now);
        }
    }
    return changed;
}

size_t tv_cues_write(const tv_cues *c, char *out, size_t cap)
{
    size_t n = 0;
    int w = snprintf(out, cap, "cueloop %d\n", c->loop);
    if (w < 0 || (size_t)w >= cap) {
        return 0;
    }
    n = (size_t)w;
    for (int i = 0; i < c->count; i++) {
        const tv_cue *q = &c->list[i];
        w = snprintf(out + n, cap - n, "cue %.2f %c", (double)q->duration, q->in_beats ? 'b' : 's');
        if (w < 0 || (size_t)w >= cap - n) {
            return 0;
        }
        n += (size_t)w;
        for (int l = 0; l < TV_LAYERS; l++) {
            w = snprintf(out + n, cap - n, " %d", q->cols[l]);
            if (w < 0 || (size_t)w >= cap - n) {
                return 0;
            }
            n += (size_t)w;
        }
        w = snprintf(out + n, cap - n, " %s\n", q->name);
        if (w < 0 || (size_t)w >= cap - n) {
            return 0;
        }
        n += (size_t)w;
    }
    return n;
}

/* Parses "<dur> <s|b> <c0>..<cN> <name>" (what follows "cue " / "cue add ").
 * Returns 1 on success. Shared with the remote command parser. */
static int parse_cue_fields(const char *p, tv_cue *q)
{
    char unit = 0;
    int used = 0;
    double dur = 0;
    memset(q, 0, sizeof *q);
    if (sscanf(p, "%lf %c%n", &dur, &unit, &used) != 2 || (unit != 's' && unit != 'b')) {
        return 0;
    }
    p += used;
    q->duration = (float)dur;
    q->in_beats = unit == 'b';
    for (int l = 0; l < TV_LAYERS; l++) {
        int col = 0;
        if (sscanf(p, "%d%n", &col, &used) != 1) {
            return 0;
        }
        q->cols[l] = col;
        p += used;
    }
    while (*p == ' ') {
        p++;
    }
    size_t n = 0;
    while (p[n] && p[n] != '\n' && p[n] != '\r' && n + 1 < sizeof q->name) {
        q->name[n] = p[n];
        n++;
    }
    q->name[n] = 0;
    return 1;
}

int tv_cue_parse_fields(const char *p, tv_cue *q)
{
    return parse_cue_fields(p, q);
}

int tv_cues_parse(tv_cues *c, const char *text)
{
    tv_cues_init(c);
    const char *line = text;
    while (line && *line) {
        const char *eol = strchr(line, '\n');
        int loop;
        tv_cue q;
        if (sscanf(line, "cueloop %d", &loop) == 1) {
            c->loop = loop != 0;
        } else if (strncmp(line, "cue ", 4) == 0 && parse_cue_fields(line + 4, &q)) {
            tv_cues_add(c, &q);
        }
        line = eol ? eol + 1 : NULL;
    }
    return c->count;
}
