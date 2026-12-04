/* outmode.c - see outmode.h. */
#include "outmode.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void tv_outmode_connector(const char *display_name, char *out, int out_len)
{
    if (out_len <= 0) {
        return;
    }
    out[0] = 0;
    if (!display_name) {
        return;
    }
    const char *open = strrchr(display_name, '(');
    const char *close = open ? strchr(open, ')') : NULL;
    if (open && close && close > open + 1) {
        snprintf(out, (size_t)out_len, "%.*s", (int)(close - open - 1), open + 1);
    } else {
        snprintf(out, (size_t)out_len, "%s", display_name);
    }
}

int tv_outmode_parse(const char *text, const char *connector, tv_outmode *out, int max)
{
    int n = 0, inside = 0;
    size_t clen = connector ? strlen(connector) : 0;
    if (!text || clen == 0) {
        return 0;
    }
    for (const char *line = text; *line;) {
        const char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);
        if (len > 0 && line[0] != ' ' && line[0] != '\t') {
            /* an output's first line: its connector, then the description */
            inside = len >= clen && !strncmp(line, connector, clen) && (len == clen || line[clen] == ' ');
        } else if (inside) {
            tv_outmode m = {0};
            char rest[64] = "";
            char buf[160];
            snprintf(buf, sizeof buf, "%.*s", (int)len, line);
            if (sscanf(buf, " %dx%d px, %f Hz%63[^\n]", &m.w, &m.h, &m.hz, rest) >= 3 && m.w > 0 && m.h > 0 &&
                m.hz > 1.0f) {
                m.current = strstr(rest, "current") != NULL;
                m.preferred = strstr(rest, "preferred") != NULL;
                int dup = -1;
                for (int i = 0; i < n; i++) {
                    if (out[i].w == m.w && out[i].h == m.h && lroundf(out[i].hz) == lroundf(m.hz)) {
                        dup = i;
                        break;
                    }
                }
                if (dup >= 0) {
                    if (m.current && !out[dup].current) {
                        /* the display is in this very variant: keep its exact rate */
                        out[dup].hz = m.hz;
                        out[dup].current = 1;
                    }
                    out[dup].preferred |= m.preferred;
                } else if (n < max) {
                    out[n++] = m;
                }
            }
        }
        if (!end) {
            break;
        }
        line = end + 1;
    }
    return n;
}

int tv_outmode_pick(const tv_outmode *modes, int n, int w, int h, float hz)
{
    int best = -1;
    for (int i = 0; i < n; i++) {
        if (modes[i].w == w && modes[i].h == h && (best < 0 || fabsf(modes[i].hz - hz) < fabsf(modes[best].hz - hz))) {
            best = i;
        }
    }
    return best;
}

int tv_outmode_setting_parse(const char *text, int *w, int *h, float *hz)
{
    *w = *h = 0;
    *hz = 0.0f;
    if (!text) {
        return -1;
    }
    if (!strncmp(text, "auto", 4)) {
        return 0;
    }
    int tw = 0, th = 0;
    float thz = 0.0f;
    if (sscanf(text, "%dx%d@%f", &tw, &th, &thz) != 3 || tw < 160 || th < 120 || tw > 8192 || th > 8192 ||
        !(thz > 1.0f) || thz > 500.0f) {
        return -1;
    }
    *w = tw;
    *h = th;
    *hz = thz;
    return 0;
}

void tv_outmode_setting_write(int w, int h, float hz, char *out, int out_len)
{
    if (w <= 0 || h <= 0) {
        snprintf(out, (size_t)out_len, "auto");
    } else {
        snprintf(out, (size_t)out_len, "%dx%d@%f", w, h, (double)hz);
    }
}

void tv_outmode_monitor(const char *display_name, char *out, int out_len)
{
    if (out_len <= 0) {
        return;
    }
    out[0] = 0;
    if (!display_name) {
        return;
    }
    size_t n = strlen(display_name);
    const char *open = strrchr(display_name, '(');
    if (open && n > 0 && display_name[n - 1] == ')') {
        n = (size_t)(open - display_name);
    }
    while (n > 0 && (display_name[n - 1] == ' ' || display_name[n - 1] == '\t')) {
        n--;
    }
    if (n >= (size_t)out_len) {
        n = (size_t)out_len - 1;
    }
    memcpy(out, display_name, n);
    out[n] = 0;
}

/* One line of the file: the setting's text, then (after blanks) the monitor it
 * is for; no monitor = the line for all other monitors. Returns the line's
 * length including its line end; *name / *name_len give the monitor. */
static size_t file_line(const char *line, const char **name, size_t *name_len)
{
    size_t len = strcspn(line, "\n");
    size_t end = len;
    while (end > 0 && (line[end - 1] == '\r' || line[end - 1] == ' ' || line[end - 1] == '\t')) {
        end--;
    }
    size_t i = 0;
    while (i < end && line[i] != ' ' && line[i] != '\t') {
        i++;
    }
    while (i < end && (line[i] == ' ' || line[i] == '\t')) {
        i++;
    }
    *name = line + i;
    *name_len = end - i;
    return line[len] ? len + 1 : len;
}

static int same_monitor(const char *name, size_t name_len, const char *monitor)
{
    return strlen(monitor) == name_len && memcmp(name, monitor, name_len) == 0;
}

int tv_outmode_file_find(const char *text, const char *monitor, int *w, int *h, float *hz)
{
    int found = 0;
    *w = *h = 0;
    *hz = 0.0f;
    if (!monitor) {
        monitor = "";
    }
    for (const char *line = text ? text : ""; *line;) {
        const char *name;
        size_t name_len;
        size_t len = file_line(line, &name, &name_len);
        int own = monitor[0] && same_monitor(name, name_len, monitor);
        if ((own || (name_len == 0 && found == 0)) && found < 2) {
            int lw, lh;
            float lhz;
            if (tv_outmode_setting_parse(line, &lw, &lh, &lhz) == 0) {
                *w = lw;
                *h = lh;
                *hz = lhz;
                found = own ? 2 : 1;
            }
        }
        line += len;
    }
    return found;
}

int tv_outmode_file_set(const char *text, const char *monitor, int w, int h, float hz, char *out, int out_len)
{
    char setting[64];
    size_t n = 0;
    if (!monitor) {
        monitor = "";
    }
    if (out_len <= 0 || strpbrk(monitor, "\r\n")) {
        return -1;
    }
    out[0] = 0;
    for (const char *line = text ? text : ""; *line;) {
        const char *name;
        size_t name_len;
        size_t len = file_line(line, &name, &name_len);
        size_t body = strcspn(line, "\r\n");
        if (body > 0 && !same_monitor(name, name_len, monitor)) {
            if (n + body + 2 > (size_t)out_len) {
                return -1;
            }
            memcpy(out + n, line, body);
            n += body;
            out[n++] = '\n';
        }
        line += len;
    }
    tv_outmode_setting_write(w, h, hz, setting, sizeof setting);
    size_t need = strlen(setting) + (monitor[0] ? 1 + strlen(monitor) : 0) + 1;
    if (n + need + 1 > (size_t)out_len) {
        return -1;
    }
    n += (size_t)snprintf(out + n, (size_t)out_len - n, "%s%s%s\n", setting, monitor[0] ? " " : "", monitor);
    out[n] = 0;
    return 0;
}
