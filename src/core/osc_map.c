/* osc_map.c - see osc_map.h. */
#include "osc_map.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void tv_osc_map_init(tv_osc_map *m)
{
    memset(m, 0, sizeof *m);
}

/* Writes a formatted address; returns its length, or 0 if it does not fit. */
static size_t gen(char *out, size_t cap, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(out, cap, fmt, ap);
    va_end(ap);
    return w > 0 && (size_t)w < cap ? (size_t)w : 0;
}

size_t tv_osc_address_gen(char *out, size_t cap, tv_ctl_kind kind, int a, int b)
{
    if (!out || cap == 0) {
        return 0;
    }
    switch (kind) {
    case TV_CTL_TRIGGER:
        return a >= 0 && a < TV_LAYERS && b >= 0 && b < TV_COLUMNS ? gen(out, cap, "/layer/%d/slot/%d", a, b) : 0;
    case TV_CTL_TRIGGER_COLUMN:
        return a >= 0 && a < TV_COLUMNS ? gen(out, cap, "/column/%d", a) : 0;
    case TV_CTL_CLEAR_LAYER:
        return a >= 0 && a < TV_LAYERS ? gen(out, cap, "/layer/%d/clear", a) : 0;
    case TV_CTL_BYPASS:
        return a >= 0 && a < TV_LAYERS ? gen(out, cap, "/layer/%d/bypass", a) : 0;
    case TV_CTL_FX_TOGGLE:
        if (a == -1) {
            return b >= 0 && b < TV_MASTER_FX ? gen(out, cap, "/master/fx/%d", b) : 0;
        }
        return a >= 0 && a < TV_LAYERS && b >= 0 && b < TV_LAYER_FX ? gen(out, cap, "/layer/%d/fx/%d", a, b) : 0;
    case TV_CTL_BLEND_STEP:
        if (a < 0 || a >= TV_LAYERS) {
            return 0;
        }
        return gen(out, cap, "/layer/%d/blend/%s", a, b > 0 ? "next" : "prev");
    case TV_CTL_XITION_STEP:
        if (a < 0 || a >= TV_LAYERS) {
            return 0;
        }
        return gen(out, cap, "/layer/%d/xition/%s", a, b > 0 ? "next" : "prev");
    case TV_CTL_SIDE:
        if (a < 0 || a >= TV_LAYERS || (b != TV_XFADE_A && b != TV_XFADE_B)) {
            return 0;
        }
        return gen(out, cap, "/layer/%d/side/%s", a, b == TV_XFADE_A ? "a" : "b");
    case TV_CTL_SELECT_LAYER:
        return a >= 0 && a < TV_LAYERS ? gen(out, cap, "/layer/%d/select", a) : 0;
    case TV_CTL_SLICE_LAYER:
        return a >= 0 && a < TV_LAYERS ? gen(out, cap, "/layer/%d/slicelayer", a) : 0;
    case TV_CTL_BLACKOUT:
        return gen(out, cap, "/blackout");
    case TV_CTL_FREEZE:
        return gen(out, cap, "/freeze");
    case TV_CTL_TAP:
        return gen(out, cap, "/tap");
    case TV_CTL_ACCENT:
        return gen(out, cap, "/accent");
    case TV_CTL_BPM_RESET:
        return gen(out, cap, "/bpmreset");
    case TV_CTL_SLICE: {
        int div = tv_slice_div(a);
        return div ? gen(out, cap, "/slice/%d", div) : 0;
    }
    case TV_CTL_OPACITY:
        return a >= 0 && a < TV_LAYERS ? gen(out, cap, "/layer/%d/opacity", a) : 0;
    case TV_CTL_MASTER:
        return gen(out, cap, "/master/opacity");
    case TV_CTL_CROSSFADE:
        return gen(out, cap, "/master/crossfade");
    case TV_CTL_TRANSITION:
        return a >= 0 && a < TV_LAYERS ? gen(out, cap, "/layer/%d/transition", a) : 0;
    case TV_CTL_PARAM:
        return a >= 0 && a < TV_FX_PARAMS ? gen(out, cap, "/param/%d", a) : 0;
    default:
        return 0;
    }
}

int tv_osc_declare(tv_osc_map *m, tv_ctl ctl)
{
    char addr[TV_OSC_ADDR_LEN];
    if (!tv_osc_address_gen(addr, sizeof addr, ctl.kind, ctl.a, ctl.b)) {
        return -1;
    }
    for (int i = 0; i < m->count; i++) {
        if (strcmp(m->items[i].addr, addr) == 0) {
            m->items[i].ctl = ctl; /* declared again: the address is the same */
            return i;
        }
    }
    if (m->count >= TV_OSC_MAX_ADDRESSES) {
        return -1;
    }
    tv_osc_entry *e = &m->items[m->count++];
    snprintf(e->addr, sizeof e->addr, "%s", addr);
    e->ctl = ctl;
    return m->count - 1;
}

static void decl(tv_osc_map *m, tv_ctl_kind kind, int a, int b)
{
    tv_ctl ctl = {kind, a, b};
    tv_osc_declare(m, ctl);
}

void tv_osc_declare_all(tv_osc_map *m)
{
    for (int layer = 0; layer < TV_LAYERS; layer++) {
        for (int col = 0; col < TV_COLUMNS; col++) {
            decl(m, TV_CTL_TRIGGER, layer, col);
        }
        decl(m, TV_CTL_CLEAR_LAYER, layer, 0);
        decl(m, TV_CTL_BYPASS, layer, 0);
        for (int f = 0; f < TV_LAYER_FX; f++) {
            decl(m, TV_CTL_FX_TOGGLE, layer, f);
        }
        decl(m, TV_CTL_BLEND_STEP, layer, 1);
        decl(m, TV_CTL_BLEND_STEP, layer, -1);
        decl(m, TV_CTL_XITION_STEP, layer, 1);
        decl(m, TV_CTL_XITION_STEP, layer, -1);
        decl(m, TV_CTL_SIDE, layer, TV_XFADE_A);
        decl(m, TV_CTL_SIDE, layer, TV_XFADE_B);
        decl(m, TV_CTL_SELECT_LAYER, layer, 0);
        decl(m, TV_CTL_SLICE_LAYER, layer, 0);
        decl(m, TV_CTL_OPACITY, layer, 0);
        decl(m, TV_CTL_TRANSITION, layer, 0);
    }
    for (int col = 0; col < TV_COLUMNS; col++) {
        decl(m, TV_CTL_TRIGGER_COLUMN, col, 0);
    }
    for (int f = 0; f < TV_MASTER_FX; f++) {
        decl(m, TV_CTL_FX_TOGGLE, -1, f);
    }
    decl(m, TV_CTL_MASTER, 0, 0);
    decl(m, TV_CTL_CROSSFADE, 0, 0);
    decl(m, TV_CTL_BLACKOUT, 0, 0);
    decl(m, TV_CTL_FREEZE, 0, 0);
    decl(m, TV_CTL_TAP, 0, 0);
    decl(m, TV_CTL_ACCENT, 0, 0);
    decl(m, TV_CTL_BPM_RESET, 0, 0);
    for (int step = 0; step < TV_SLICE_STEPS; step++) {
        decl(m, TV_CTL_SLICE, step, 0);
    }
    for (int p = 0; p < TV_FX_PARAMS; p++) {
        decl(m, TV_CTL_PARAM, p, 0);
    }
}

const char *tv_osc_address_of(const tv_osc_map *m, const tv_ctl *ctl)
{
    char addr[TV_OSC_ADDR_LEN];
    if (!tv_osc_address_gen(addr, sizeof addr, ctl->kind, ctl->a, ctl->b)) {
        return NULL;
    }
    int i = tv_osc_lookup(m, addr);
    return i >= 0 ? m->items[i].addr : NULL;
}

int tv_osc_lookup(const tv_osc_map *m, const char *addr)
{
    if (!addr || !*addr) {
        return -1;
    }
    for (int i = 0; i < m->count; i++) {
        if (strcmp(m->items[i].addr, addr) == 0) {
            return i;
        }
    }
    return -1;
}

/* --- decoding one OSC packet ------------------------------------------- */

static int be32(const unsigned char *p)
{
    return (int)(((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3]);
}

static uint64_t be64(const unsigned char *p)
{
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) {
        v = (v << 8) | p[i];
    }
    return v;
}

static float be_float(const unsigned char *p)
{
    uint32_t u = (uint32_t)be32(p);
    float f;
    memcpy(&f, &u, sizeof f);
    return f;
}

static double be_double(const unsigned char *p)
{
    uint64_t u = be64(p);
    double d;
    memcpy(&d, &u, sizeof d);
    return d;
}

/* Reads one OSC string at p: int32 length, that many bytes, a null and pad to
 * a multiple of 4. On success returns the pointer past it and, if text is not
 * NULL, copies the string NUL-terminated (truncated to cap-1). */
static const unsigned char *read_str(const unsigned char *p, const unsigned char *end, char *text, size_t cap, int *ok)
{
    *ok = 0;
    if ((size_t)(end - p) < 4) {
        return NULL;
    }
    int n = be32(p);
    if (n < 0 || (size_t)n + 1 > (size_t)(end - p - 4)) {
        return NULL;
    }
    size_t adv = 4 + (size_t)((n + 4) & ~3);
    if ((size_t)(end - p) < adv) {
        return NULL;
    }
    if (text && cap > 0) {
        size_t k = (size_t)n < cap - 1 ? (size_t)n : cap - 1;
        memcpy(text, p + 4, k);
        text[k] = 0;
    }
    *ok = 1;
    return p + adv;
}

/* Decodes one packet: a plain message, or a bundle whose messages are
 * unwrapped in order (nested bundles too, to a depth of 4). */
static int decode_packet(const unsigned char *p, const unsigned char *end, tv_osc_msg *out, int max, int depth)
{
    if (!p || end - p < 4 || max <= 0) {
        return 0;
    }
    int n = be32(p);
    if (n < 0 || (size_t)n > (size_t)(end - p - 4)) {
        return 0;
    }
    const unsigned char *body = p + 4;
    const unsigned char *bend = body + n;
    if (n >= 16 && memcmp(body, "#bundle", 7) == 0 && body[7] == 0) {
        if (depth >= 4 || bend - body < 16) {
            return 0; /* the 8-byte time tag is missing */
        }
        const unsigned char *q = body + 16; /* past "#bundle\0" and the time tag */
        int got = 0;
        while (bend - q >= 4 && got < max) {
            int k = be32(q);
            if (k < 0 || (size_t)k > (size_t)(bend - q - 4)) {
                break;
            }
            got += decode_packet(q, q + 4 + k, out + got, max - got, depth + 1);
            q += 4 + k;
        }
        return got;
    }
    char addr[TV_OSC_ADDR_LEN];
    int ok = 0;
    const unsigned char *q = read_str(body, bend, addr, sizeof addr, &ok);
    if (!ok || !addr[0]) {
        return 0;
    }
    tv_osc_msg *m = &out[0];
    snprintf(m->addr, sizeof m->addr, "%s", addr);
    m->nvals = 0;
    /* The type tag string is optional: a message with no arguments (a button
     * press sent as just an address) has none. */
    char tags[TV_OSC_MAX_ARGS + 2];
    if (bend - q >= 4) {
        int ok2 = 0;
        const unsigned char *q2 = read_str(q, bend, tags, sizeof tags, &ok2);
        if (!ok2 || tags[0] != ',') {
            return 1; /* damaged or not a type tag: keep what we have */
        }
        q = q2;
        for (char *t = tags + 1; *t && m->nvals < TV_OSC_MAX_ARGS; t++) {
            if (*t == 'i') {
                if (bend - q < 4) {
                    break;
                }
                m->vals[m->nvals++] = (float)be32(q);
                q += 4;
            } else if (*t == 'f') {
                if (bend - q < 4) {
                    break;
                }
                m->vals[m->nvals++] = be_float(q);
                q += 4;
            } else if (*t == 'd') {
                if (bend - q < 8) {
                    break;
                }
                m->vals[m->nvals++] = (float)be_double(q);
                q += 8;
            } else if (*t == 'T' || *t == 'F') {
                m->vals[m->nvals++] = *t == 'T' ? 1.0f : 0.0f;
            } else if (*t == 's') {
                int ok3 = 0;
                q = read_str(q, bend, NULL, 0, &ok3);
                if (!ok3) {
                    break;
                }
            } else if (*t == 'b') {
                if (bend - q < 4) {
                    break;
                }
                int k = be32(q);
                if (k < 0 || (size_t)k > (size_t)(bend - q - 4)) {
                    break;
                }
                q += 4 + (size_t)k;
            } else if (*t == 'N' || *t == 'I') {
                /* nothing / undefined: no value */
            } else {
                break; /* an unknown type tag ends the arguments */
            }
        }
    }
    return 1;
}

int tv_osc_decode(const unsigned char *buf, int len, tv_osc_msg *out, int max)
{
    if (!buf || len <= 0 || !out || max <= 0) {
        return 0;
    }
    return decode_packet((const unsigned char *)buf, (const unsigned char *)buf + len, out, max, 0);
}

int tv_osc_map_apply(tv_osc_map *m, const tv_osc_msg *msg, tv_control *c, double now)
{
    if (!m || !msg || !c) {
        return 0;
    }
    int i = tv_osc_lookup(m, msg->addr);
    if (i < 0) {
        return 0;
    }
    float v = 1.0f;
    if (msg->nvals > 0) {
        v = msg->vals[0];
        if (!(v >= 0.0f)) {
            return 0; /* NaN */
        }
    } else if (!tv_ctl_is_continuous(m->items[i].ctl.kind)) {
        v = 1.0f; /* a message with no numbers presses the button */
    } else {
        return 0; /* a continuous control needs its number */
    }
    return tv_control_apply(c, &m->items[i].ctl, v, now);
}

int tv_osc_map_apply_text(tv_osc_map *m, const char *text, tv_control *c, double now)
{
    if (!text || !c) {
        return 0;
    }
    int applied = 0;
    const char *line = text;
    while (line && *line) {
        const char *eol = strchr(line, '\n');
        size_t len = eol ? (size_t)(eol - line) : strlen(line);
        char buf[TV_OSC_ADDR_LEN + 64];
        if (len >= sizeof buf) {
            len = sizeof buf - 1;
        }
        memcpy(buf, line, len);
        buf[len] = 0;
        line = eol ? eol + 1 : NULL;

        char *s = buf;
        while (*s == ' ' || *s == '\t' || *s == '\r') {
            s++;
        }
        if (!*s || *s == '#') {
            continue;
        }
        tv_osc_msg msg;
        char *sep = s;
        while (*sep && *sep != ' ' && *sep != '\t' && *sep != ',' && *sep != '\r') {
            sep++;
        }
        int has_val = 0;
        if (*sep) {
            *sep = 0;
            char *num = sep + 1;
            while (*num == ' ' || *num == '\t' || *num == ',') {
                num++;
            }
            char *endp;
            float v = (float)strtod(num, &endp);
            has_val = endp != num && v == v; /* not empty and not NaN */
            if (has_val) {
                msg.vals[0] = v;
            }
        }
        size_t alen = strlen(s);
        if (alen >= sizeof msg.addr) {
            alen = sizeof msg.addr - 1;
        }
        memcpy(msg.addr, s, alen);
        msg.addr[alen] = 0;
        msg.nvals = has_val ? 1 : 0;
        applied += tv_osc_map_apply(m, &msg, c, now);
    }
    return applied;
}