/* web.c - see web.h. */
#include "web.h"

#include "../core/remote.h"
#include "../video/camera.h"
#include "../video/thumb.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define STATE_CAP 131072
#define LIB_CAP 262144
#define BODY_CAP 16384
#define HEADER_CAP 8192
#define FILE_CAP (768 * 1024)
#define STATE_PERIOD_S 0.125
#define LIB_PERIOD_S 3.0
#define ACTIVE_S 3.0 /* no authenticated request for this long: nobody is looking, stop building JSON */
#define CLIP_MAX 1024
#define MAX_PIN_FAILS 10
#define LOCKOUT_S 30
#define MAX_CLIENTS 16          /* addresses whose wrong PINs are counted */
#define GLOBAL_FAILS_PER_MIN 30 /* wrong PINs per minute from all addresses together */
#define PIN_MIN_DIGITS 4
#define PIN_MAX_DIGITS 8
#define SHADER_THUMB_BYTES ((size_t)TV_SHADER_THUMB_W * TV_SHADER_THUMB_H * 4)
#define REQUEST_DEADLINE_S 3.0 /* a whole request must arrive within this */

struct tv_web {
    int listen_fd;
    char pin[PIN_MAX_DIGITS + 1];
    char web_dir[512], clip_dir[512];
    pthread_t thread;
    int thread_started;
    volatile int quit;

    pthread_mutex_t lock;
    pthread_cond_t done; /* a command request was processed */
    /* all below guarded by lock */
    char *state;
    size_t state_len;
    char *lib;
    size_t lib_len;
    int librev;
    int hit; /* an authenticated /api request arrived since the frame loop last looked */
    /* thumbnails of shaders, copied from the engine by the frame loop; by
     * library index, rgba = NULL until the first copy */
    struct {
        char file[64];
        int type; /* tv_shader_type */
        int stamp;
        uint8_t *rgba;
    } sthumbs[TV_SHADERLIB_MAX];
    /* one command request in flight between the server and the frame loop */
    char body[BODY_CAP];
    int req_state; /* 0 none, 1 waiting for the frame loop, 2 answered */
    int req_ok;
    char req_bad[160];
    /* server thread only */
    struct {
        uint32_t ip;
        int fails;
        int trusted; /* has sent the right PIN at least once */
        time_t locked_until, last_seen;
    } clients[MAX_CLIENTS];
    int global_fails;  /* wrong PINs from all addresses in the current minute */
    int global_budget; /* how many of those are allowed: fewer for a short PIN */
    time_t global_window;
    /* frame loop only */
    double last_state, last_lib;
    double last_hit; /* frame-loop time of the last request seen through `hit` */
    int lib_generation;
};

/* ---- frame-loop side --------------------------------------------------- */

static int cmp_names(const void *a, const void *b)
{
    return strcasecmp((const char *)a, (const char *)b);
}

static size_t append(char *out, size_t cap, size_t n, const char *text)
{
    size_t len = strlen(text);
    if (n == 0 || n + len + 1 >= cap) {
        return 0;
    }
    memcpy(out + n, text, len + 1);
    return n + len;
}

static int is_clip_name(const char *name);

/* Adds the clips of one folder to the list: the clip folder itself (sub = "")
 * or a folder inside it, whose clips are named "sub/file". Returns the count. */
static int list_clips(const char *clip_dir, const char *sub, char names[][TV_NAME_LEN], int count, int max)
{
    char path[700];
    snprintf(path, sizeof path, "%s%s%s", clip_dir, sub[0] ? "/" : "", sub);
    DIR *d = opendir(path);
    struct dirent *e;
    while (d && (e = readdir(d)) && count < max) {
        if (e->d_name[0] != '.' && is_clip_name(e->d_name) && strlen(sub) + 1 + strlen(e->d_name) < TV_NAME_LEN) {
            char name[400];
            snprintf(name, sizeof name, "%s%s%s", sub, sub[0] ? "/" : "", e->d_name);
            memcpy(names[count++], name, strlen(name) + 1); /* fits: checked above */
        }
    }
    if (d) {
        closedir(d);
    }
    return count;
}

/* Builds the /api/library document. Returns its length, 0 if it does not fit. */
static size_t build_library(tv_app *app, char *out, size_t cap)
{
    static char names[CLIP_MAX][TV_NAME_LEN];
    char num[96];
    size_t n = 0;
    int w = snprintf(out, cap, "{\"blends\":[");
    n = (size_t)w;
    for (int b = 0; b < TV_BLEND_COUNT && n; b++) {
        if (b) {
            n = append(out, cap, n, ",");
        }
        n = n ? tv_json_string(out, cap, n, tv_blend_name((tv_blend)b)) : 0;
    }
    n = append(out, cap, n, "],\"clips\":[");
    const int max = CLIP_MAX - TV_CAMERA_MAX; /* room is kept for the cameras */
    int count = list_clips(app->clip_dir, "", names, 0, max);
    DIR *d = opendir(app->clip_dir);
    struct dirent *e;
    while (d && (e = readdir(d))) { /* and the folders one level down */
        if (e->d_name[0] != '.' && e->d_type == DT_DIR && strlen(e->d_name) < 32) {
            count = list_clips(app->clip_dir, e->d_name, names, count, max);
        }
    }
    if (d) {
        closedir(d);
    }
    qsort(names, (size_t)count, sizeof names[0], cmp_names);
    /* Cameras present right now, after the files: "cam:N" (video/camera.h). */
    tv_camera cams[TV_CAMERA_MAX];
    int n_cams = tv_camera_list(cams, TV_CAMERA_MAX);
    for (int i = 0; i < n_cams && count < CLIP_MAX; i++) {
        snprintf(names[count++], TV_NAME_LEN, "%s", cams[i].name);
    }
    for (int i = 0; i < count && n; i++) {
        if (i) {
            n = append(out, cap, n, ",");
        }
        n = n ? tv_json_string(out, cap, n, names[i]) : 0;
    }
    for (int type = 0; type < 2 && n; type++) {
        n = append(out, cap, n, type == 0 ? "],\"sources\":[" : "],\"effects\":[");
        int first = 1;
        for (int i = 0; i < app->lib.count && n; i++) {
            const tv_shader *s = &app->lib.items[i];
            if ((int)s->meta.type != type || s->missing || !s->prog) {
                continue;
            }
            n = append(out, cap, n, first ? "{\"file\":" : ",{\"file\":");
            first = 0;
            n = n ? tv_json_string(out, cap, n, s->file) : 0;
            n = append(out, cap, n, ",\"name\":");
            n = n ? tv_json_string(out, cap, n, s->meta.name) : 0;
            if (s->meta.text) {
                n = append(out, cap, n, ",\"text\":1");
            }
            n = append(out, cap, n, ",\"params\":[");
            for (int p = 0; p < s->meta.n_params && n; p++) {
                const tv_shader_param *sp = &s->meta.params[p];
                n = append(out, cap, n, p ? ",{\"label\":" : "{\"label\":");
                n = n ? tv_json_string(out, cap, n, sp->label) : 0;
                snprintf(num, sizeof num, ",\"min\":%.4g,\"max\":%.4g,\"def\":%.4g}", (double)sp->min, (double)sp->max,
                         (double)sp->def);
                n = append(out, cap, n, num);
            }
            n = append(out, cap, n, "]}");
        }
    }
    n = append(out, cap, n, "]}");
    return n;
}

void tv_web_poll(tv_web *w, tv_app *app, double now)
{
    if (!w) {
        return;
    }
    tv_remote remote = {&app->ctl, &app->cues, 0};

    /* A command request waiting? Apply its lines and answer. */
    pthread_mutex_lock(&w->lock);
    if (w->hit) {
        w->hit = 0;
        if (now - w->last_hit >= ACTIVE_S) {
            /* somebody is back after a quiet spell: rebuild both documents now */
            w->last_state = w->last_lib = -1e9;
        }
        w->last_hit = now;
    }
    if (w->req_state == 1) {
        w->req_ok = 1;
        w->req_bad[0] = 0;
        char *line = w->body;
        while (line && *line) {
            char *eol = strchr(line, '\n');
            if (eol) {
                *eol = 0;
            }
            size_t len = strlen(line);
            if (len > 0 && line[len - 1] == '\r') {
                line[len - 1] = 0;
            }
            if (line[0] && !tv_remote_apply(&remote, line, now) && w->req_ok) {
                w->req_ok = 0;
                snprintf(w->req_bad, sizeof w->req_bad, "%.150s", line);
            }
            line = eol ? eol + 1 : NULL;
        }
        w->req_state = 2;
        pthread_cond_broadcast(&w->done);
        /* answer at once with fresh state */
        w->last_state = -1e9;
    }
    pthread_mutex_unlock(&w->lock);
    tv_app_after_control(app, now);
    if (remote.want_save) {
        int r = tv_app_save(app, 1);
        tv_app_notify(app, now,
                      r < 0                   ? "Save failed"
                      : !app->session_path[0] ? "Saving is off (--comp)"
                                              : "Composition saved (web)");
    }

    /* Thumbnails of shaders the engine has rendered since the last look
     * (a few per call: each copy is 58 kB under the lock). */
    for (int i = 0, copied = 0; i < app->lib.count && i < TV_SHADERLIB_MAX && copied < 4; i++) {
        int stamp = 0;
        const uint8_t *px = tv_engine_shader_thumb_pixels(app->engine, i, &stamp);
        if (!px || stamp == w->sthumbs[i].stamp) {
            continue;
        }
        pthread_mutex_lock(&w->lock);
        if (!w->sthumbs[i].rgba) {
            w->sthumbs[i].rgba = malloc(SHADER_THUMB_BYTES);
        }
        if (w->sthumbs[i].rgba) {
            memcpy(w->sthumbs[i].rgba, px, SHADER_THUMB_BYTES);
            snprintf(w->sthumbs[i].file, sizeof w->sthumbs[i].file, "%s", app->lib.items[i].file);
            w->sthumbs[i].type = (int)app->lib.items[i].meta.type;
            w->sthumbs[i].stamp = stamp;
        }
        pthread_mutex_unlock(&w->lock);
        copied++;
    }

    /* Nobody asking lately: the library (a directory scan and a look at the cameras) is left
     * as it is. It is always built once (the first request must find something), and again at
     * the first request after a pause. */
    int active = now - w->last_hit < ACTIVE_S || w->lib_len == 0 || w->state_len == 0;
    if (active && (now - w->last_lib >= LIB_PERIOD_S || app->lib.generation != w->lib_generation)) {
        static char lib[LIB_CAP];
        w->last_lib = now;
        w->lib_generation = app->lib.generation;
        size_t n = build_library(app, lib, sizeof lib);
        pthread_mutex_lock(&w->lock);
        if (n > 0 && (n != w->lib_len || memcmp(lib, w->lib, n) != 0)) {
            memcpy(w->lib, lib, n + 1);
            w->lib_len = n;
            w->librev++;
        }
        pthread_mutex_unlock(&w->lock);
    }
    /* The state costs little to build, so with nobody asking it is still refreshed once a
     * second: a single request out of the blue (a script) then gets a recent answer. */
    if (now - w->last_state >= (active ? STATE_PERIOD_S : 1.0)) {
        static char state[STATE_CAP];
        char output[96] = "";
        tv_layer_status st[TV_LAYERS];
        tv_remote_extra x;
        w->last_state = now;
        if (app->out.show) {
            snprintf(output, sizeof output, "HDMI %dx%d", app->out.show_w, app->out.show_h);
        }
        x.fps = app->fps;
        x.output = output;
        for (int l = 0; l < TV_LAYERS; l++) {
            tv_engine_layer_status(app->engine, l, &st[l]);
            x.layer_error[l] = st[l].error;
        }
        pthread_mutex_lock(&w->lock);
        x.librev = w->librev;
        pthread_mutex_unlock(&w->lock);
        size_t n = tv_remote_state_json(&remote, &x, now, state, sizeof state);
        if (n > 0) {
            pthread_mutex_lock(&w->lock);
            memcpy(w->state, state, n + 1);
            w->state_len = n;
            pthread_mutex_unlock(&w->lock);
        }
    }
}

/* ---- server thread ------------------------------------------------------ */

static void send_all(int fd, const char *data, size_t len)
{
    while (len > 0) {
        ssize_t k = send(fd, data, len, MSG_NOSIGNAL);
        if (k <= 0) {
            return;
        }
        data += k;
        len -= (size_t)k;
    }
}

static void respond(int fd, const char *status, const char *type, const char *body, size_t len)
{
    char head[256];
    int n = snprintf(head, sizeof head,
                     "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\n"
                     "Connection: close\r\n\r\n",
                     status, type, len);
    send_all(fd, head, (size_t)n);
    send_all(fd, body, len);
}

static void respond_text(int fd, const char *status, const char *text)
{
    respond(fd, status, "text/plain; charset=utf-8", text, strlen(text));
}

static void respond_file(int fd, const char *path, const char *type)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        respond_text(fd, "404 Not Found", "not found");
        return;
    }
    char *buf = malloc(FILE_CAP);
    if (!buf) {
        fclose(f);
        respond_text(fd, "500 Internal Server Error", "out of memory");
        return;
    }
    size_t n = fread(buf, 1, FILE_CAP, f);
    fclose(f);
    respond(fd, "200 OK", type, buf, n);
    free(buf);
}

/* Decodes %XX and '+' in place. */
static void url_decode(char *s)
{
    char *o = s;
    for (; *s; s++) {
        if (*s == '%' && s[1] && s[2]) {
            char hex[3] = {s[1], s[2], 0};
            *o++ = (char)strtol(hex, NULL, 16);
            s += 2;
        } else {
            *o++ = *s == '+' ? ' ' : *s;
        }
    }
    *o = 0;
}

/* Value of a header (case-insensitive name), copied trimmed into out. */
static int header_value(const char *head, const char *name, char *out, size_t cap)
{
    size_t nl = strlen(name);
    for (const char *p = head; (p = strchr(p, '\n')) != NULL;) {
        p++;
        if (strncasecmp(p, name, nl) == 0 && p[nl] == ':') {
            p += nl + 1;
            while (*p == ' ') {
                p++;
            }
            size_t n = 0;
            while (p[n] && p[n] != '\r' && p[n] != '\n' && n + 1 < cap) {
                out[n] = p[n];
                n++;
            }
            out[n] = 0;
            return 1;
        }
    }
    return 0;
}

/* 1 if `pin_text` is the right PIN.
 *
 * Guessing is limited three ways:
 *  - per address: MAX_PIN_FAILS wrong PINs lock that address for LOCKOUT_S;
 *  - the table of addresses never forgets an address that is locked, has
 *    failures on record or has authenticated (so cycling through addresses to
 *    push an entry out does not reset a counter); when no entry can be reused
 *    an unknown address is refused;
 *  - in total: after the budget of wrong PINs within a minute (GLOBAL_FAILS_PER_MIN,
 *    less for a PIN shorter than 6 digits: see tv_web_start), only
 *    addresses that have already authenticated are served for the rest of
 *    that minute. The operator's own browser keeps working; spreading guesses
 *    over many addresses gains nothing.
 * The price, accepted on purpose: while somebody is guessing, a browser that
 * has not authenticated yet may have to wait up to a minute even with the
 * right PIN. Without that total limit, guesses spread over addresses would
 * be unlimited. Restarting TurVJ gives a new PIN and an empty table.
 * With a 6-digit PIN that is at most 30 guesses a minute against a million. */
static int pin_ok(tv_web *w, uint32_t ip, const char *pin_text)
{
    time_t t = time(NULL);
    int slot = -1, reuse = -1;
    if (t - w->global_window >= 60) {
        w->global_window = t;
        w->global_fails = 0;
    }
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (w->clients[i].last_seen != 0 && w->clients[i].ip == ip) {
            slot = i;
            break;
        }
        /* An entry may be reused if it is unused, or not locked and silent
         * for two minutes (an hour for an address that authenticated). The
         * failure count of a reused entry is lost, which is harmless: the
         * total budget below bounds guessing whatever the addresses are. */
        int idle = (int)(t - w->clients[i].last_seen);
        int forgettable = w->clients[i].last_seen == 0 ||
                          (t >= w->clients[i].locked_until && idle > (w->clients[i].trusted ? 3600 : 120));
        if (forgettable && (reuse < 0 || w->clients[i].last_seen < w->clients[reuse].last_seen)) {
            reuse = i;
        }
    }
    if (slot < 0) {
        if (reuse < 0) {
            /* The table is full of addresses that must be remembered. Do not
             * turn the newcomer away for that (16 misbehaving addresses must
             * not shut everyone else out): judge it against the total budget
             * alone, without an entry of its own. */
            if (w->global_fails >= w->global_budget) {
                return 0;
            }
            if (pin_text && strcmp(pin_text, w->pin) == 0) {
                return 1;
            }
            w->global_fails++;
            return 0;
        }
        slot = reuse;
        memset(&w->clients[slot], 0, sizeof w->clients[slot]);
        w->clients[slot].ip = ip;
    }
    w->clients[slot].last_seen = t;
    if (t < w->clients[slot].locked_until) {
        return 0;
    }
    if (w->global_fails >= w->global_budget && !w->clients[slot].trusted) {
        return 0;
    }
    if (pin_text && strcmp(pin_text, w->pin) == 0) {
        w->clients[slot].fails = 0;
        w->clients[slot].trusted = 1;
        return 1;
    }
    w->global_fails++;
    if (++w->clients[slot].fails >= MAX_PIN_FAILS) {
        w->clients[slot].fails = 0;
        w->clients[slot].locked_until = t + LOCKOUT_S;
        fprintf(stderr, "turvj: web: %d wrong PINs from one address, it is locked out for %d s\n", MAX_PIN_FAILS,
                LOCKOUT_S);
    }
    return 0;
}

static double mono_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

/* 1 if the name ends in one of the video extensions TurVJ lists as clips. */
static int is_clip_name(const char *name)
{
    static const char *const exts[] = {".mov", ".mp4", ".mkv", ".avi", ".m4v", ".webm"};
    const char *dot = strrchr(name, '.');
    for (size_t i = 0; dot && i < sizeof exts / sizeof exts[0]; i++) {
        if (strcasecmp(dot, exts[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Sends a TW x TH RGBA picture as an uncompressed 24-bit BMP (160x90: 43 kB).
 * `bottom_up`: the rows of `rgba` already run bottom-up, as BMP wants them. */
enum { TW = 160, TH = 90 };
static void send_bmp(int fd, const uint8_t *rgba, int bottom_up)
{
    static uint8_t bmp[54 + TW * TH * 3]; /* server thread only */
    memset(bmp, 0, 54);
    bmp[0] = 'B';
    bmp[1] = 'M';
    uint32_t size = sizeof bmp, off = 54, hdr = 40, bw = TW, bh = TH;
    memcpy(bmp + 2, &size, 4); /* the device is little-endian, like BMP */
    memcpy(bmp + 10, &off, 4);
    memcpy(bmp + 14, &hdr, 4);
    memcpy(bmp + 18, &bw, 4);
    memcpy(bmp + 22, &bh, 4);
    bmp[26] = 1;                   /* planes */
    bmp[28] = 24;                  /* bits per pixel */
    for (int y = 0; y < TH; y++) { /* BMP pixels are BGR */
        const uint8_t *s = rgba + (size_t)(bottom_up ? y : TH - 1 - y) * TW * 4;
        uint8_t *d = bmp + 54 + (size_t)y * TW * 3;
        for (int x = 0; x < TW; x++) {
            d[x * 3 + 0] = s[x * 4 + 2];
            d[x * 3 + 1] = s[x * 4 + 1];
            d[x * 3 + 2] = s[x * 4 + 0];
        }
    }
    char head[200];
    int hn = snprintf(head, sizeof head,
                      "HTTP/1.1 200 OK\r\nContent-Type: image/bmp\r\nContent-Length: %zu\r\n"
                      "Cache-Control: private, no-store\r\nConnection: close\r\n\r\n",
                      sizeof bmp);
    send_all(fd, head, (size_t)hn);
    send_all(fd, (const char *)bmp, sizeof bmp);
}

static void handle(tv_web *w, int fd, uint32_t ip)
{
    /* The socket's own timeout is per read; a client trickling bytes could hold
     * the (single) server for long. The whole request gets one deadline. */
    double deadline = mono_now() + REQUEST_DEADLINE_S;
    static char req[HEADER_CAP + BODY_CAP + 1];
    size_t got = 0;
    char *body = NULL;
    /* read until the end of the headers */
    while (got < HEADER_CAP) {
        ssize_t k = recv(fd, req + got, HEADER_CAP - got, 0);
        if (k <= 0 || mono_now() > deadline) {
            return;
        }
        got += (size_t)k;
        req[got] = 0;
        body = strstr(req, "\r\n\r\n");
        if (body) {
            break;
        }
    }
    if (!body) {
        respond_text(fd, "431 Request Header Fields Too Large", "headers too large");
        return;
    }
    *body = 0; /* req = request line + headers */
    body += 4;
    size_t body_have = got - (size_t)(body - req);

    char method[8], target[600];
    if (sscanf(req, "%7s %599s", method, target) != 2) {
        respond_text(fd, "400 Bad Request", "bad request");
        return;
    }
    char *query = strchr(target, '?');
    if (query) {
        *query++ = 0;
    }

    if (!strcmp(method, "GET") && (!strcmp(target, "/") || !strcmp(target, "/index.html"))) {
        char path[600];
        snprintf(path, sizeof path, "%s/index.html", w->web_dir);
        respond_file(fd, path, "text/html; charset=utf-8");
        return;
    }
    if (!strcmp(method, "GET") && !strcmp(target, "/thumb")) {
        char name[200] = "", pin[16] = "", path[800];
        int shader_type = -1; /* "&kind=source|effect": a shader's picture, not a clip's */
        if (query && strncmp(query, "name=", 5) == 0) {
            char *amp = strchr(query, '&');
            if (amp) {
                *amp = 0;
                if (!strcmp(amp + 1, "kind=source")) {
                    shader_type = TV_SHADER_SOURCE;
                } else if (!strcmp(amp + 1, "kind=effect")) {
                    shader_type = TV_SHADER_EFFECT;
                }
            }
            snprintf(name, sizeof name, "%s", query + 5);
            url_decode(name);
        }
        /* The page fetches thumbnails with the X-Pin header (never in the URL). */
        header_value(req, "X-Pin", pin, sizeof pin);
        if (!pin_ok(w, ip, pin)) {
            respond_text(fd, "403 Forbidden", "PIN");
            return;
        }
        if (shader_type >= 0) {
            static uint8_t pic[SHADER_THUMB_BYTES]; /* server thread only */
            int found = 0;
            pthread_mutex_lock(&w->lock);
            for (int i = 0; i < TV_SHADERLIB_MAX && !found; i++) {
                if (w->sthumbs[i].rgba && w->sthumbs[i].type == shader_type && !strcmp(w->sthumbs[i].file, name)) {
                    memcpy(pic, w->sthumbs[i].rgba, sizeof pic);
                    found = 1;
                }
            }
            pthread_mutex_unlock(&w->lock);
            if (found) {
                send_bmp(fd, pic, 1);
            } else {
                respond_text(fd, "404 Not Found", "not found");
            }
            return;
        }
        /* only a clip file in the clip folder, or in a folder one level down */
        const char *slash = strchr(name, '/');
        if (!name[0] || name[0] == '.' || strchr(name, '\\') || !is_clip_name(name) ||
            (slash && (slash[1] == '.' || strchr(slash + 1, '/')))) {
            respond_text(fd, "404 Not Found", "not found");
            return;
        }
        char clip[200];
        snprintf(clip, sizeof clip, "%s", name);
        char *dot = strrchr(name, '.');
        if (dot) {
            *dot = 0;
        }
        snprintf(path, sizeof path, "%s/%s.jpg", w->clip_dir, name);
        FILE *jpg = fopen(path, "rb");
        if (jpg) {
            fclose(jpg);
            respond_file(fd, path, "image/jpeg");
            return;
        }
        /* No .jpg next to the clip: decode its first frame. */
        static uint8_t rgba[TW * TH * 4];
        snprintf(path, sizeof path, "%s/%s", w->clip_dir, clip);
        if (tv_thumb_load(path, TW, TH, rgba) != 0) {
            respond_text(fd, "404 Not Found", "not found");
            return;
        }
        send_bmp(fd, rgba, 0);
        return;
    }
    if (strncmp(target, "/api/", 5) != 0) {
        respond_text(fd, "404 Not Found", "not found");
        return;
    }
    char pin_header[16] = "";
    header_value(req, "X-Pin", pin_header, sizeof pin_header);
    if (!pin_ok(w, ip, pin_header)) {
        respond_text(fd, "403 Forbidden", "PIN");
        return;
    }
    pthread_mutex_lock(&w->lock);
    w->hit = 1;
    pthread_mutex_unlock(&w->lock);
    if (!strcmp(method, "GET") && (!strcmp(target, "/api/state") || !strcmp(target, "/api/library"))) {
        int is_state = !strcmp(target, "/api/state");
        pthread_mutex_lock(&w->lock);
        size_t len = is_state ? w->state_len : w->lib_len;
        char *copy = malloc(len + 1);
        if (copy) {
            memcpy(copy, is_state ? w->state : w->lib, len + 1);
        }
        pthread_mutex_unlock(&w->lock);
        if (!copy || len == 0) {
            respond_text(fd, "503 Service Unavailable", "not ready");
        } else {
            respond(fd, "200 OK", "application/json; charset=utf-8", copy, len);
        }
        free(copy);
        return;
    }
    if (!strcmp(method, "POST") && !strcmp(target, "/api/cmd")) {
        char val[32];
        size_t want = header_value(req, "Content-Length", val, sizeof val) ? (size_t)strtoul(val, NULL, 10) : 0;
        if (want == 0 || want >= BODY_CAP) {
            respond_text(fd, "400 Bad Request", "empty or too large body");
            return;
        }
        while (body_have < want) {
            ssize_t k = recv(fd, body + body_have, want - body_have, 0);
            if (k <= 0 || mono_now() > deadline) {
                return;
            }
            body_have += (size_t)k;
        }
        body[want] = 0;
        /* hand the lines to the frame loop and wait for its verdict */
        struct timespec until;
        clock_gettime(CLOCK_REALTIME, &until);
        until.tv_nsec += 500 * 1000000L;
        if (until.tv_nsec >= 1000000000L) {
            until.tv_sec++;
            until.tv_nsec -= 1000000000L;
        }
        pthread_mutex_lock(&w->lock);
        memcpy(w->body, body, want + 1);
        w->req_state = 1;
        int rc = 0;
        while (w->req_state == 1 && rc == 0) {
            rc = pthread_cond_timedwait(&w->done, &w->lock, &until);
        }
        int answered = w->req_state == 2, ok = w->req_ok;
        char bad[160];
        snprintf(bad, sizeof bad, "%s", w->req_bad);
        w->req_state = 0;
        pthread_mutex_unlock(&w->lock);
        if (!answered) {
            respond_text(fd, "503 Service Unavailable", "busy");
        } else if (ok) {
            respond_text(fd, "200 OK", "ok");
        } else {
            respond_text(fd, "400 Bad Request", bad);
        }
        return;
    }
    respond_text(fd, "404 Not Found", "not found");
}

static void *server_thread(void *arg)
{
    tv_web *w = arg;
    while (!w->quit) {
        struct sockaddr_in peer;
        socklen_t peer_len = sizeof peer;
        memset(&peer, 0, sizeof peer);
        int fd = accept(w->listen_fd, (struct sockaddr *)&peer, &peer_len);
        if (fd < 0) {
            if (w->quit) {
                break;
            }
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                usleep(100 * 1000); /* e.g. out of descriptors: do not spin */
            }
            continue; /* accept timed out (SO_RCVTIMEO) or was interrupted */
        }
        /* A stalled client must not block the server for long. */
        struct timeval tv = {1, 0};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
        handle(w, fd, peer.sin_addr.s_addr);
        close(fd);
    }
    return NULL;
}

tv_web *tv_web_start(int port, const char *web_dir, const char *clip_dir, const char *pin_file)
{
    tv_web *w = calloc(1, sizeof *w);
    if (!w) {
        return NULL;
    }
    w->state = calloc(1, STATE_CAP);
    w->lib = calloc(1, LIB_CAP);
    w->listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (!w->state || !w->lib || w->listen_fd < 0) {
        goto fail;
    }
    int one = 1;
    setsockopt(w->listen_fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct timeval tv = {1, 0}; /* accept() wakes up once a second to see `quit` */
    setsockopt(w->listen_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);
    if (bind(w->listen_fd, (struct sockaddr *)&addr, sizeof addr) != 0 || listen(w->listen_fd, 8) != 0) {
        fprintf(stderr, "turvj: web: cannot listen on port %d: %s\n", port, strerror(errno));
        goto fail;
    }
    /* The PIN only has to keep other people on the same Wi-Fi from fiddling
     * with the show; it is not a secret worth more than /dev/urandom. */
    unsigned seed = (unsigned)time(NULL) ^ (unsigned)getpid();
    FILE *r = fopen("/dev/urandom", "rb");
    if (r) {
        if (fread(&seed, sizeof seed, 1, r) != 1) {
            seed ^= 0x9e3779b9u;
        }
        fclose(r);
    }
    snprintf(w->pin, sizeof w->pin, "%06d", 100000 + (int)(seed % 900000u));
    /* A PIN of the owner's choice, the same on every run, if the file has one. */
    FILE *pf = pin_file ? fopen(pin_file, "r") : NULL;
    if (pf) {
        char line[32] = "";
        if (fgets(line, sizeof line, pf)) {
            line[strcspn(line, "\r\n \t")] = 0;
            size_t len = strlen(line);
            if (len >= PIN_MIN_DIGITS && len <= PIN_MAX_DIGITS && strspn(line, "0123456789") == len) {
                snprintf(w->pin, sizeof w->pin, "%s", line);
            } else {
                fprintf(stderr, "turvj: web: %s does not hold a PIN of %d to %d digits; using a random one\n", pin_file,
                        PIN_MIN_DIGITS, PIN_MAX_DIGITS);
            }
        }
        fclose(pf);
    }
    /* A shorter PIN has fewer possibilities, so it gets fewer guesses: 3 a
     * minute for 4 digits (a day and more to try half of them), 6 for 5 digits,
     * GLOBAL_FAILS_PER_MIN from 6 digits up. */
    size_t digits = strlen(w->pin);
    w->global_budget = digits >= 6 ? GLOBAL_FAILS_PER_MIN : digits == 5 ? 6 : 3;
    snprintf(w->web_dir, sizeof w->web_dir, "%s", web_dir);
    snprintf(w->clip_dir, sizeof w->clip_dir, "%s", clip_dir);
    pthread_mutex_init(&w->lock, NULL);
    pthread_cond_init(&w->done, NULL);
    w->last_state = w->last_lib = w->last_hit = -1e9;
    w->lib_generation = -1;
    if (pthread_create(&w->thread, NULL, server_thread, w) != 0) {
        fprintf(stderr, "turvj: web: cannot start the server thread\n");
        goto fail;
    }
    w->thread_started = 1;
    fprintf(stderr, "turvj: web interface on port %d, PIN %s\n", port, w->pin);
    return w;

fail:
    if (w->listen_fd >= 0) {
        close(w->listen_fd);
    }
    free(w->state);
    free(w->lib);
    for (int i = 0; i < TV_SHADERLIB_MAX; i++) {
        free(w->sthumbs[i].rgba);
    }
    free(w);
    return NULL;
}

void tv_web_stop(tv_web *w)
{
    if (!w) {
        return;
    }
    w->quit = 1;
    if (w->thread_started) {
        pthread_join(w->thread, NULL);
    }
    close(w->listen_fd);
    free(w->state);
    free(w->lib);
    free(w);
}

const char *tv_web_pin(const tv_web *w)
{
    return w ? w->pin : "";
}
