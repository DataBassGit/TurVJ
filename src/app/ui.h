/* ui.h - the panel user interface (640x480), modelled on Resolume Arena.
 *
 * Screen, top to bottom:
 *   header       output state, tempo, frame rate and frame times
 *   top area     output preview (while a generator that is not on air is
 *                being edited: that generator instead); master level,
 *                crossfader, master effects, name of the show
 *   slicer       right of the preview, under the master row: a toggle per layer
 *                and six note keys; a key works while A is held on it, and
 *                left / right then moves the held note to the next key
 *   layer rows   one per layer, top layer first: the layer strip (opacity,
 *                blend, two effects, transition) and 8 of its clip slots; a
 *                wider grid scrolls sideways with the cursor
 *   column row   triggers a whole column; "+" after the last one adds a column
 *   inspector    the parameters of the generator or effect under the cursor
 *   footer       what the buttons do right now
 *
 * Buttons (grid):
 *   D-pad        move the cursor              A   trigger / toggle
 *   B            stop the layer               X   choose content or effect
 *   Y            edit parameters              L1/R1  value down / up
 *   L2/R2        blend mode back / forward    Start  blackout   Select  freeze
 *   Menu+X       tap tempo                    Menu+A shows      Menu+B stop all
 *   Menu+Y       MIDI learn for what the cursor is on (also in the parameter editor)
 *   Menu+Start   quit (handled by the frame loop)
 * X on a layer's opacity puts the layer on side A or B of the crossfader, or
 * on neither. In the column row A on "+" adds a column and B removes the last
 * one if it is empty.
 * The show menu (Menu+A): save the show, save it under a new name (typed on
 * the keyboard), start an empty one, or load a saved one; loading and "new"
 * take a second press of A, deleting a show two presses of X. The same menu
 * leads to the corner pin of the output: L1/R1 = corner, D-pad = move it,
 * Y = fine / coarse steps, A = corner back, X twice = all back, B = save and
 * leave.
 * In the parameter editor: up/down choose, left/right change, A = default,
 * B or Y = back; on a text generator X opens the keyboard (it also opens when
 * a text generator is put into a slot): D-pad = key, A = type, B = delete,
 * X = space, L1 = capitals, R1 = accented letters, Y = done. In the content browser: up/down, left/right = page, A =
 * take, B = cancel.
 *
 * Every change goes through core/control.h or core/deck.h; the UI holds no
 * copy of the composition.
 */
#ifndef TV_UI_H
#define TV_UI_H

#include "../core/padmap.h"
#include "app.h"

typedef struct tv_ui tv_ui;

/* Creates the UI state. Needs a current GL context (thumbnail textures). */
tv_ui *tv_ui_create(tv_app *app);
void tv_ui_destroy(tv_ui *ui);

/* A button was pressed (or auto-repeated). `pad` tells which buttons are held
 * (for the Menu combinations). */
void tv_ui_button(tv_ui *ui, tv_button b, const tv_pad_state *pad, double now);

/* A button was let go. Menu pressed and released on its own (no other button
 * in between) toggles the beat accents. */
void tv_ui_release(tv_ui *ui, tv_button b, double now);

/* Draws the whole panel into the bound framebuffer of app->out.ui_w x ui_h. */
void tv_ui_draw(tv_ui *ui, double now);

#endif
