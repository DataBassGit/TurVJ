/* outputs.c - see outputs.h. */
#include "outputs.h"

#include <stdio.h>
#include <string.h>

/* The panel is the DSI display; anything else is an external (show) display. */
static void find_displays(int *panel, int *external)
{
    int n = SDL_GetNumVideoDisplays();
    *panel = 0;
    *external = -1;
    for (int i = 0; i < n; i++) {
        const char *name = SDL_GetDisplayName(i);
        if (name && strstr(name, "DSI")) {
            *panel = i;
            break;
        }
    }
    for (int i = 0; i < n; i++) {
        if (i != *panel) {
            *external = i;
            break;
        }
    }
}

void tv_outputs_reopen_ui(tv_outputs *o)
{
    int panel, external;
    if (o->windowed || !o->ui) {
        return;
    }
    find_displays(&panel, &external);
    SDL_Window *w =
        SDL_CreateWindow("TurVJ", SDL_WINDOWPOS_UNDEFINED_DISPLAY(panel), SDL_WINDOWPOS_UNDEFINED_DISPLAY(panel), 640,
                         480, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!w) {
        fprintf(stderr, "turvj: cannot reopen the panel window: %s\n", SDL_GetError());
        return;
    }
    if (SDL_GL_MakeCurrent(w, o->gl) != 0) {
        fprintf(stderr, "turvj: cannot use the new panel window: %s\n", SDL_GetError());
        SDL_DestroyWindow(w);
        SDL_GL_MakeCurrent(o->ui, o->gl);
        return;
    }
    SDL_DestroyWindow(o->ui);
    o->ui = w;
    o->ui_display = panel;
}

static int refresh_show(tv_outputs *o)
{
    int panel, external;
    find_displays(&panel, &external);
    if (o->windowed) {
        external = -1; /* development: no second window unless asked (--show) */
    }
    if (external >= 0 && !o->show) {
        o->show = SDL_CreateWindow("TurVJ show", SDL_WINDOWPOS_UNDEFINED_DISPLAY(external),
                                   SDL_WINDOWPOS_UNDEFINED_DISPLAY(external), 1280, 720,
                                   SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP);
        if (!o->show) {
            fprintf(stderr, "turvj: cannot open show window: %s\n", SDL_GetError());
            return 0;
        }
        o->show_display = external;
        const char *name = SDL_GetDisplayName(external);
        snprintf(o->show_name, sizeof o->show_name, "%s", name ? name : "external");
        fprintf(stderr, "turvj: show output on display %d (%s)\n", external, o->show_name);
        return 1;
    }
    if (external < 0 && o->show) {
        SDL_GL_MakeCurrent(o->ui, o->gl);
        SDL_DestroyWindow(o->show);
        o->show = NULL;
        o->show_w = o->show_h = 0;
        o->show_name[0] = 0;
        fprintf(stderr, "turvj: show output gone, preview only\n");
        tv_outputs_reopen_ui(o);
        return 1;
    }
    return 0;
}

int tv_outputs_init(tv_outputs *o, int windowed, char *err, int err_len)
{
    memset(o, 0, sizeof *o);
    o->windowed = windowed;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);

    int panel, external;
    find_displays(&panel, &external);
    o->ui_display = panel;
    Uint32 flags = SDL_WINDOW_OPENGL | (windowed ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
    o->ui = SDL_CreateWindow("TurVJ", SDL_WINDOWPOS_UNDEFINED_DISPLAY(panel), SDL_WINDOWPOS_UNDEFINED_DISPLAY(panel),
                             640, 480, flags);
    if (!o->ui) {
        snprintf(err, (size_t)err_len, "cannot open UI window: %s", SDL_GetError());
        return -1;
    }
    o->gl = SDL_GL_CreateContext(o->ui);
    if (!o->gl) {
        snprintf(err, (size_t)err_len, "cannot create OpenGL ES 3 context: %s", SDL_GetError());
        return -1;
    }
    refresh_show(o);
    tv_outputs_bind_ui(o);
    return 0;
}

int tv_outputs_handle_event(tv_outputs *o, const SDL_Event *ev)
{
    if (ev->type == SDL_DISPLAYEVENT &&
        (ev->display.event == SDL_DISPLAYEVENT_CONNECTED || ev->display.event == SDL_DISPLAYEVENT_DISCONNECTED)) {
        if (ev->display.event == SDL_DISPLAYEVENT_DISCONNECTED && o->show &&
            (int)ev->display.display == o->show_display) {
            /* Our display went away: drop the window, then look again (another
             * external display may still be there). */
            SDL_GL_MakeCurrent(o->ui, o->gl);
            SDL_DestroyWindow(o->show);
            o->show = NULL;
            o->show_w = o->show_h = 0;
            o->show_name[0] = 0;
            tv_outputs_reopen_ui(o);
            refresh_show(o);
            return 1;
        }
        return refresh_show(o);
    }
    return 0;
}

void tv_outputs_reopen_show(tv_outputs *o)
{
    if (!o->show) {
        return;
    }
    SDL_GL_MakeCurrent(o->ui, o->gl);
    SDL_DestroyWindow(o->show);
    o->show = NULL;
    o->show_w = o->show_h = 0;
    o->show_name[0] = 0;
    SDL_PumpEvents(); /* let SDL hear about the display's new mode first */
    refresh_show(o);
}

void tv_outputs_bind_ui(tv_outputs *o)
{
    SDL_GL_MakeCurrent(o->ui, o->gl);
    SDL_GL_GetDrawableSize(o->ui, &o->ui_w, &o->ui_h);
}

int tv_outputs_bind_show(tv_outputs *o)
{
    if (!o->show) {
        return 0;
    }
    SDL_GL_MakeCurrent(o->show, o->gl);
    SDL_GL_GetDrawableSize(o->show, &o->show_w, &o->show_h);
    return 1;
}

void tv_outputs_swap_ui(tv_outputs *o)
{
    /* SDL's Wayland backend keeps ONE swap interval for all windows, so it is
     * set before each swap. Exactly one window paces the frame loop: the show
     * if present, else the panel. Waiting on both would add the waits. */
    SDL_GL_SetSwapInterval(o->show || o->no_vsync ? 0 : 1);
    SDL_GL_SwapWindow(o->ui);
}

void tv_outputs_swap_show(tv_outputs *o)
{
    if (o->show) {
        SDL_GL_SetSwapInterval(o->no_vsync ? 0 : 1);
        SDL_GL_SwapWindow(o->show);
    }
}

void tv_outputs_destroy(tv_outputs *o)
{
    if (o->gl) {
        SDL_GL_DeleteContext(o->gl);
    }
    if (o->show) {
        SDL_DestroyWindow(o->show);
    }
    if (o->ui) {
        SDL_DestroyWindow(o->ui);
    }
    memset(o, 0, sizeof *o);
}
