/* nav.h - where the cursor is on the panel, and how the D-pad moves it.
 *
 * The panel is laid out like Resolume Arena, as rows of cells:
 *
 *   row 0                master row: master level, crossfader, master fx 1, 2
 *   row 1                beat slicer, layers: one toggle per layer, layer 1 first
 *   row 2                beat slicer, notes: 1/1 .. 1/32, held like piano keys
 *   rows 3..TV_LAYERS+2  one row per layer, TOP layer first (the first of them
 *                        = the highest layer, as on Resolume's screen). Cells 0..4
 *                        are the layer strip (opacity, blend, fx 1, fx 2,
 *                        transition), one cell per clip slot from cell 5 on (the grid is 8..TV_COLUMNS wide).
 *   the last row         column row: one cell per column, triggering the whole
 *                        column, and after the last one a "+" cell that adds a
 *                        column (absent when the grid is TV_COLUMNS wide)
 *
 * The grid can be wider than the panel shows: `columns` is how wide it is now
 * (the UI keeps it in step with the deck), and the UI scrolls so the cursor
 * stays in view.
 *
 * Left/right moves inside a row and stops at its ends; up/down changes row and
 * lands on the cell that sits above/below on screen. Pure C, unit-tested
 * (tests/test_control.c).
 */
#ifndef TV_NAV_H
#define TV_NAV_H

#include "deck.h"
#include "slice.h"

#define TV_NAV_STRIP_CELLS 5
#define TV_NAV_MASTER_CELLS 4
#define TV_NAV_ROWS (TV_LAYERS + 4)

enum { TV_STRIP_OPACITY = 0, TV_STRIP_BLEND, TV_STRIP_FX1, TV_STRIP_FX2, TV_STRIP_TRANSITION };
enum { TV_MASTER_LEVEL = 0, TV_MASTER_CROSSFADE, TV_MASTER_FX1, TV_MASTER_FX2 };

typedef struct {
    int row, cell;
    int columns; /* width of the grid, TV_COLUMNS_MIN..TV_COLUMNS */
} tv_nav;

/* Cursor on the first slot of the bottom layer: where a set usually starts. */
void tv_nav_init(tv_nav *n);

/* Tells the cursor how wide the grid is now; a cursor beyond the new right end
 * moves onto the last cell of its row. */
void tv_nav_set_columns(tv_nav *n, int columns);

/* Moves by one step: dx = -1/0/+1 (left/right), dy = -1/0/+1 (up/down on
 * screen; up = towards the master row). */
void tv_nav_move(tv_nav *n, int dx, int dy);

/* What the cursor is on. */
int tv_nav_is_master(const tv_nav *n);
int tv_nav_is_columns(const tv_nav *n);
/* Layer index (0 = bottom layer) of a layer toggle of the beat slicer, else -1. */
int tv_nav_slice_layer(const tv_nav *n);
/* Step 0..TV_SLICE_STEPS-1 of a note key of the beat slicer, else -1. */
int tv_nav_slice_step(const tv_nav *n);
/* Layer index (0 = bottom layer) of a layer row, else -1. */
int tv_nav_layer(const tv_nav *n);
/* Slot column (0-based) if the cursor is on a clip slot or on a column cell of
 * the column row, else -1. */
int tv_nav_column(const tv_nav *n);
/* 1 if the cursor is on the "+" cell of the column row. */
int tv_nav_is_add(const tv_nav *n);
/* Strip cell (TV_STRIP_*) if the cursor is in a layer strip, else -1. */
int tv_nav_strip(const tv_nav *n);

#endif
