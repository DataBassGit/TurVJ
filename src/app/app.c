/* app.c - see app.h. */
#include "app.h"

#include "../core/comp_io.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define COMP_TEXT_MAX 65536

/* The text of the composition as last written or loaded; saving compares
 * against it so an unchanged composition costs no SD-card write. */
static char saved_text[COMP_TEXT_MAX];

void tv_app_notify(tv_app *a, double now, const char *text)
{
    snprintf(a->message, sizeof a->message, "%s", text);
    a->message_until = now + 4.0;
    fprintf(stderr, "turvj: %s\n", text);
}

void tv_app_after_control(tv_app *a, double now)
{
    if (!a->ctl.freeze_changed) {
        return;
    }
    a->ctl.freeze_changed = 0;
    if (a->deck.freeze) {
        a->freeze_start = now;
    } else if (a->engine) {
        tv_engine_shift_time(a->engine, now - a->freeze_start);
    }
}

/* The composition and the cue list as text (the cue list rides in the same
 * file, as extra lines). Returns the length, 0 if it does not fit. */
static size_t compose(tv_app *a, char *text, size_t cap)
{
    a->deck.bpm = (float)a->tempo.bpm;
    size_t n = tv_comp_write(&a->deck, text, cap);
    if (n == 0) {
        return 0;
    }
    size_t m = tv_cues_write(&a->cues, text + n, cap - n);
    return m == 0 ? 0 : n + m;
}

/* Writes text to path through a temporary file: rename() replaces the old file
 * in one step, so a power cut leaves either the old file or the new one, never
 * half of one. Returns 0, or -1. */
static int write_file(const char *path, const char *text, size_t n)
{
    char tmp[720];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) {
        return -1;
    }
    int ok = fwrite(text, 1, n, f) == n;
    ok = fclose(f) == 0 && ok;
    if (!ok || rename(tmp, path) != 0) {
        remove(tmp);
        return -1;
    }
    return 0;
}

/* What the session file holds: the composition, the cue list, and the name of
 * the show it came from. Returns the length, 0 if it does not fit. */
static size_t session_text(tv_app *a, char *text, size_t cap)
{
    size_t n = compose(a, text, cap);
    if (n == 0 || !a->show_name[0]) {
        return n;
    }
    int w = snprintf(text + n, cap - n, "show %s\n", a->show_name);
    return w < 0 || (size_t)w >= cap - n ? 0 : n + (size_t)w;
}

int tv_app_save(tv_app *a, int force)
{
    static char text[COMP_TEXT_MAX];
    if (!a->session_path[0]) {
        return 0;
    }
    size_t n = session_text(a, text, sizeof text);
    if (n == 0) {
        return -1;
    }
    if (!force && strcmp(text, saved_text) == 0) {
        return 0;
    }
    if (write_file(a->session_path, text, n) != 0) {
        return -1;
    }
    memcpy(saved_text, text, n + 1);
    return 1;
}

int tv_app_load(tv_app *a, const char *path, double now)
{
    static char text[COMP_TEXT_MAX];
    char err[80];
    FILE *f = fopen(path, "rb");
    if (!f) {
        return -1;
    }
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    if (tv_comp_parse(text, &a->deck, err, sizeof err) != 0) {
        fprintf(stderr, "turvj: %s: %s\n", path, err);
        tv_deck_init(&a->deck);
        if (!strcmp(path, a->session_path)) {
            /* The autosave would write over it: keep the unreadable file. */
            char bad[720];
            snprintf(bad, sizeof bad, "%s.bad", path);
            if (rename(path, bad) == 0) {
                tv_app_notify(a, now, "Last session could not be loaded, saved as session.turvj.bad");
            }
        }
        return -1;
    }
    tv_tempo_set_bpm(&a->tempo, a->deck.bpm, now);
    tv_cues_parse(&a->cues, text);
    /* "show <name>": the show this session came from (the last such line counts). */
    a->show_name[0] = 0;
    for (const char *line = text; line; line = strchr(line, '\n') ? strchr(line, '\n') + 1 : NULL) {
        if (strncmp(line, "show ", 5) == 0) {
            char raw[TV_NAME_LEN];
            size_t k = strcspn(line + 5, "\r\n");
            snprintf(raw, sizeof raw, "%.*s", (int)(k < sizeof raw - 1 ? k : sizeof raw - 1), line + 5);
            if (tv_app_show_name(raw, a->show_name) != 0) {
                a->show_name[0] = 0;
            }
        }
    }
    /* Remember the canonical form, so the first autosave is not a rewrite. */
    if (session_text(a, saved_text, sizeof saved_text) == 0) {
        saved_text[0] = 0;
    }
    return 0;
}

void tv_app_warp_load(tv_app *a)
{
    char text[128];
    tv_warp_init(&a->warp);
    FILE *f = a->warp_path[0] ? fopen(a->warp_path, "rb") : NULL;
    if (!f) {
        return;
    }
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    text[strcspn(text, "\r\n")] = 0;
    float h[9];
    /* a pin that cannot be drawn is as good as none */
    if (tv_warp_parse(text, &a->warp) != 0 || tv_warp_matrix(&a->warp, h) != 0) {
        fprintf(stderr, "turvj: %s: not a usable corner pin, ignored\n", a->warp_path);
        tv_warp_init(&a->warp);
    }
}

int tv_app_warp_save(tv_app *a)
{
    char text[128];
    if (!a->warp_path[0] || tv_warp_write(&a->warp, text, sizeof text - 1) != 0) {
        return -1;
    }
    size_t n = strlen(text);
    text[n++] = '\n';
    return write_file(a->warp_path, text, n);
}

void tv_app_frame_load(tv_app *a)
{
    char text[128];
    tv_outframe_init(&a->frame);
    FILE *f = a->frame_path[0] ? fopen(a->frame_path, "rb") : NULL;
    if (!f) {
        return;
    }
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    if (tv_outframe_parse(text, &a->frame) != 0) {
        fprintf(stderr, "turvj: %s: not a crop and mask, ignored\n", a->frame_path);
        tv_outframe_init(&a->frame);
    }
}

int tv_app_frame_save(tv_app *a)
{
    char text[128];
    if (!a->frame_path[0] || tv_outframe_write(&a->frame, text, sizeof text - 1) != 0) {
        return -1;
    }
    size_t n = strlen(text);
    text[n++] = '\n';
    return write_file(a->frame_path, text, n);
}

/* ---- video mode of the show output ---------------------------------------- */

/* The wanted mode for the monitor that is the show output now (the general
 * line of the file if there is no show output). */
static void outmode_resolve(tv_app *a)
{
    char monitor[sizeof a->out.show_name] = "";
    if (a->out.show) {
        tv_outmode_monitor(a->out.show_name, monitor, sizeof monitor);
    }
    tv_outmode_file_find(a->outmode_text, monitor, &a->out_w, &a->out_h, &a->out_hz);
}

void tv_app_outmode_load(tv_app *a)
{
    a->outmode_text[0] = 0;
    FILE *f = a->outmode_path[0] ? fopen(a->outmode_path, "rb") : NULL;
    if (f) {
        size_t n = fread(a->outmode_text, 1, sizeof a->outmode_text - 1, f);
        fclose(f);
        a->outmode_text[n] = 0;
    }
    outmode_resolve(a);
}

int tv_app_outmode_list(tv_app *a, tv_outmode *modes, int max)
{
    static char text[16384]; /* frame loop only */
    char connector[64];
    if (!a->out.show) {
        return 0;
    }
    tv_outmode_connector(a->out.show_name, connector, sizeof connector);
    FILE *p = popen("wlr-randr 2>/dev/null", "r");
    if (!p) {
        return 0;
    }
    size_t n = fread(text, 1, sizeof text - 1, p);
    pclose(p);
    text[n] = 0;
    return tv_outmode_parse(text, connector, modes, max);
}

/* Asks the compositor, in ONE wlr-randr call (so that both changes take effect
 * together), to put the show output `connector` into a mode - `option` is
 * "--mode" with `value`, or "--preferred" with value NULL, or NULL to leave the
 * mode alone - and to move the panel to just below a show picture show_w x
 * show_h, centred.
 *
 * The move matters: the desktop places the panel below a 1920x1080 picture, at
 * 640,1080. A larger mode (3840x2160) would then cover that spot, the two
 * outputs would overlap, and the compositor shows the panel's windows inside
 * the show picture and loses track of which window is full screen where.
 *
 * Waits for wlr-randr (a few hundredths of a second). Returns 0 if it succeeded. */
static int randr(tv_app *a, const char *connector, const char *option, const char *value, int show_w, int show_h)
{
    char panel[64] = "", pos[48];
    const char *argv[12];
    int n = 0;
    SDL_Rect pr = {0, 0, 640, 480};
    const char *panel_name = SDL_GetDisplayName(a->out.ui_display);
    if (panel_name && a->out.show && a->out.ui_display != a->out.show_display) {
        tv_outmode_connector(panel_name, panel, sizeof panel);
        SDL_GetDisplayBounds(a->out.ui_display, &pr);
    }
    argv[n++] = "wlr-randr";
    if (option) {
        argv[n++] = "--output";
        argv[n++] = connector;
        argv[n++] = option;
        if (value) {
            argv[n++] = value;
        }
    }
    if (panel[0] && strcmp(panel, connector) != 0 && show_w > 0 && show_h > 0) {
        int x = (show_w - pr.w) / 2;
        snprintf(pos, sizeof pos, "%d,%d", x > 0 ? x : 0, show_h);
        argv[n++] = "--output";
        argv[n++] = panel;
        argv[n++] = "--pos";
        argv[n++] = pos;
        if (pr.x != (x > 0 ? x : 0) || pr.y != show_h) {
            fprintf(stderr, "turvj: panel %s to %s (below the %dx%d show output)\n", panel, pos, show_w, show_h);
        } else if (!option) {
            return 0; /* already there, and no mode to set */
        }
    } else if (!option) {
        return 0;
    }
    argv[n] = NULL;
    pid_t pid = fork();
    if (pid < 0) {
        return -1;
    }
    if (pid == 0) {
        execvp("wlr-randr", (char *const *)argv);
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        return -1;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
}

/* Index of the mode the display is in (preferred = 0) or likes best (1); -1 if none is marked. */
static int marked_mode(const tv_outmode *modes, int n, int preferred)
{
    for (int i = 0; i < n; i++) {
        if (preferred ? modes[i].preferred : modes[i].current) {
            return i;
        }
    }
    return -1;
}

int tv_app_outmode_apply(tv_app *a)
{
    tv_outmode modes[TV_OUTMODE_MAX];
    char connector[64];
    char mode[64];
    outmode_resolve(a); /* the monitor may be another one than last time */
    if (!a->out.show) {
        return 0;
    }
    int n = tv_app_outmode_list(a, modes, TV_OUTMODE_MAX);
    tv_outmode_connector(a->out.show_name, connector, sizeof connector);
    int i = a->out_w > 0 ? tv_outmode_pick(modes, n, a->out_w, a->out_h, a->out_hz) : -1;
    if (i < 0 || modes[i].current) {
        /* No mode to set, but whatever mode the display is in (the compositor
         * may have chosen a large one itself), the panel must not lie under it. */
        int cur = marked_mode(modes, n, 0);
        if (cur >= 0) {
            randr(a, connector, NULL, NULL, modes[cur].w, modes[cur].h);
        }
        return i < 0 && a->out_w > 0 ? -1 : 0;
    }
    snprintf(mode, sizeof mode, "%dx%d@%fHz", modes[i].w, modes[i].h, (double)modes[i].hz);
    fprintf(stderr, "turvj: show output %s to %s\n", connector, mode);
    if (randr(a, connector, "--mode", mode, modes[i].w, modes[i].h) != 0) {
        return -1;
    }
    a->outmode_changed = 1;
    return 1;
}

int tv_app_outmode_set(tv_app *a, int w, int h, float hz)
{
    static char text[sizeof a->outmode_text]; /* frame loop only */
    char monitor[sizeof a->out.show_name] = "";
    int saved = -1;
    if (a->out.show) {
        tv_outmode_monitor(a->out.show_name, monitor, sizeof monitor);
    }
    /* kept for this monitor alone; the other monitors keep their own lines */
    if (tv_outmode_file_set(a->outmode_text, monitor, w > 0 ? w : 0, w > 0 ? h : 0, w > 0 ? hz : 0.0f, text,
                            (int)sizeof text) == 0) {
        memcpy(a->outmode_text, text, sizeof text);
        saved = a->outmode_path[0] ? write_file(a->outmode_path, text, strlen(text)) : -1;
    }
    a->out_w = w > 0 ? w : 0;
    a->out_h = w > 0 ? h : 0;
    a->out_hz = w > 0 ? hz : 0.0f;
    int applied;
    if (a->out_w > 0) {
        applied = tv_app_outmode_apply(a);
    } else {
        char connector[64];
        tv_outmode modes[TV_OUTMODE_MAX];
        tv_outmode_connector(a->out.show_name, connector, sizeof connector);
        int n_modes = tv_app_outmode_list(a, modes, TV_OUTMODE_MAX);
        int pref = marked_mode(modes, n_modes, 1);
        applied = a->out.show ? randr(a, connector, "--preferred", NULL, pref >= 0 ? modes[pref].w : 0,
                                      pref >= 0 ? modes[pref].h : 0)
                              : 0;
        a->outmode_changed = a->out.show != NULL;
    }
    return saved == 0 && applied >= 0 ? 0 : -1;
}

/* ---- shows --------------------------------------------------------------- */

int tv_app_show_name(const char *raw, char *out)
{
    size_t n = 0;
    while (*raw == ' ') {
        raw++;
    }
    for (; *raw && n < 40; raw++) {
        unsigned char ch = (unsigned char)*raw;
        out[n++] = ch < 0x20 || strchr("/\\:*?\"<>|", ch) ? '_' : (char)ch;
    }
    /* Cut inside a UTF-8 character (the next byte continues one): drop its
     * continuation bytes already copied, then its first byte. */
    if (((unsigned char)*raw & 0xC0) == 0x80) {
        while (n > 0 && ((unsigned char)out[n - 1] & 0xC0) == 0x80) {
            n--;
        }
        if (n > 0) {
            n--;
        }
    }
    /* No spaces or dots at the end. */
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == '.')) {
        n--;
    }
    out[n] = 0;
    return n > 0 && out[0] != '.' ? 0 : -1;
}

static void show_path(const tv_app *a, const char *name, char *path, size_t cap)
{
    snprintf(path, cap, "%s/%s.turvj", a->shows_dir, name);
}

int tv_app_show_save(tv_app *a, const char *name)
{
    static char text[COMP_TEXT_MAX];
    char clean[TV_NAME_LEN], path[700];
    if (!a->shows_dir[0] || tv_app_show_name(name, clean) != 0) {
        return -1;
    }
    size_t n = compose(a, text, sizeof text);
    if (n == 0) {
        return -1;
    }
    mkdir(a->shows_dir, 0755); /* fails when it exists: fine */
    show_path(a, clean, path, sizeof path);
    if (write_file(path, text, n) != 0) {
        return -1;
    }
    snprintf(a->show_name, sizeof a->show_name, "%s", clean);
    return 0;
}

/* Puts a parsed composition on the panel in place of the current one. */
static void swap_deck(tv_app *a, tv_deck *fresh, double now)
{
    for (int i = 0; i < TV_LAYERS; i++) {
        const tv_layer *old = &a->deck.layers[i];
        tv_layer *l = &fresh->layers[i];
        /* A new serial makes the engine let go of what it plays; naming the
         * old column as "previous" lets it fade out instead of cutting. */
        l->serial = old->serial + 1;
        l->previous = old->active;
        l->trigger_time = now;
    }
    fresh->blackout = a->deck.blackout;
    fresh->freeze = a->deck.freeze;
    fresh->slice = a->deck.slice; /* a held slicer stays held across a show change */
    a->deck = *fresh;
    tv_cues_stop(&a->cues);
}

int tv_app_show_load(tv_app *a, const char *name, double now)
{
    static char text[COMP_TEXT_MAX];
    static tv_deck fresh;
    char clean[TV_NAME_LEN], path[700], err[80];
    if (!a->shows_dir[0] || tv_app_show_name(name, clean) != 0) {
        return -1;
    }
    show_path(a, clean, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) {
        return -1;
    }
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    if (tv_comp_parse(text, &fresh, err, sizeof err) != 0) {
        fprintf(stderr, "turvj: %s: %s\n", path, err);
        return -1;
    }
    swap_deck(a, &fresh, now);
    tv_tempo_set_bpm(&a->tempo, a->deck.bpm, now);
    tv_cues_parse(&a->cues, text);
    snprintf(a->show_name, sizeof a->show_name, "%s", clean);
    return 0;
}

void tv_app_show_new(tv_app *a, double now)
{
    static tv_deck fresh;
    tv_deck_init(&fresh);
    fresh.bpm = (float)a->tempo.bpm; /* the tempo of the room stays */
    swap_deck(a, &fresh, now);
    tv_cues_parse(&a->cues, ""); /* an empty cue list */
    a->show_name[0] = 0;
}

int tv_app_show_delete(tv_app *a, const char *name)
{
    char clean[TV_NAME_LEN], path[700];
    if (!a->shows_dir[0] || tv_app_show_name(name, clean) != 0) {
        return -1;
    }
    show_path(a, clean, path, sizeof path);
    if (remove(path) != 0) {
        return -1;
    }
    if (!strcmp(a->show_name, clean)) {
        a->show_name[0] = 0;
    }
    return 0;
}

static int cmp_show_names(const void *x, const void *y)
{
    return strcasecmp((const char *)x, (const char *)y);
}

int tv_app_show_list(const tv_app *a, char names[][TV_NAME_LEN], int max)
{
    int n = 0;
    DIR *d = a->shows_dir[0] ? opendir(a->shows_dir) : NULL;
    struct dirent *e;
    while (d && (e = readdir(d)) && n < max) {
        size_t len = strlen(e->d_name);
        if (e->d_name[0] == '.' || len <= 6 || len - 6 >= TV_NAME_LEN || strcmp(e->d_name + len - 6, ".turvj") != 0) {
            continue;
        }
        snprintf(names[n], TV_NAME_LEN, "%.*s", (int)(len - 6), e->d_name);
        n++;
    }
    if (d) {
        closedir(d);
    }
    qsort(names, (size_t)n, TV_NAME_LEN, cmp_show_names);
    return n;
}
