/* outputs.h - the two screens: the handheld panel (UI) and the show output.
 *
 * TurVJ runs as a normal Wayland client of the handheld's compositor (labwc).
 * It opens one fullscreen window on the built-in panel for the UI and, while an
 * external display is connected, a second fullscreen window there for the show.
 * Both windows share one OpenGL ES context, so the composition rendered once
 * into an off-screen target can be drawn into both without copying.
 *
 * Without an external display there is only the UI window; the show is then
 * visible in the UI's preview only. Plugging or unplugging HDMI while the app
 * runs creates or destroys the show window (tv_outputs_handle_event).
 *
 * Why not drive KMS directly: see docs/DESIGN.md, "Outputs".
 */
#ifndef TV_OUTPUTS_H
#define TV_OUTPUTS_H

#include <SDL2/SDL.h>

typedef struct {
    SDL_Window *ui;
    SDL_Window *show; /* NULL while no external display is connected */
    SDL_GLContext gl;
    int ui_w, ui_h;     /* drawable size of the UI window in pixels */
    int show_w, show_h; /* drawable size of the show window, 0 if none */
    int ui_display, show_display;
    char show_name[160]; /* e.g. "HDMI-A-1", "" if none */
    int windowed;
    int no_vsync; /* 1 = never wait for the display (benchmarking) */
} tv_outputs;

/* Creates the UI window and the GL context, then the show window if a second
 * display exists. windowed = 1 opens ordinary windows (development on a PC).
 * Returns 0, or -1 with the reason in err. SDL video must be initialised. */
int tv_outputs_init(tv_outputs *o, int windowed, char *err, int err_len);

/* Feed every SDL event here. Returns 1 if the set of outputs changed
 * (show window created or destroyed), else 0. */
int tv_outputs_handle_event(tv_outputs *o, const SDL_Event *ev);

/* Makes the UI window current and refreshes ui_w/ui_h. */
/* Closes the show window and opens it again. Needed after the display's video
 * mode was changed under it: a window that was made for the old mode may keep
 * the old size. */
void tv_outputs_reopen_show(tv_outputs *o);

/* Replaces the panel window by a new one (the GL context is kept).
 *
 * When a display comes or goes, the compositor (labwc) can minimize the panel
 * window: the show window lands on the panel for a moment when its display is
 * switched off, or the two outputs overlap while they are laid out anew. The
 * panel window then stays minimized - the handheld shows the desktop and TurVJ
 * cannot be operated. A Wayland program cannot find out that its window is
 * minimized, nor take it out of that state, so it opens a new one: at once
 * when the show display goes, and a moment after any display came or went. */
void tv_outputs_reopen_ui(tv_outputs *o);

void tv_outputs_bind_ui(tv_outputs *o);

/* Makes the show window current and refreshes show_w/show_h.
 * Returns 0 if there is no show window (nothing bound). */
int tv_outputs_bind_show(tv_outputs *o);

/* Present the bound window. The UI swap waits for the panel's vertical sync
 * only while there is no show window; the show swap always waits (unless
 * no_vsync), so the show output paces the frame loop. Call the matching
 * tv_outputs_bind_*() first. tv_outputs_swap_show() is a no-op without a show
 * window. */
void tv_outputs_swap_ui(tv_outputs *o);
void tv_outputs_swap_show(tv_outputs *o);

void tv_outputs_destroy(tv_outputs *o);

#endif
