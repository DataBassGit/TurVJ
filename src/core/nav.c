/* nav.c - see nav.h. */
#include "nav.h"

#define ROW_SLICE_LAYERS 1
#define ROW_SLICE 2
#define ROW_LAYER0 3 /* the top layer */
#define ROW_COLUMNS (ROW_LAYER0 + TV_LAYERS)

_Static_assert(TV_NAV_ROWS == ROW_COLUMNS + 1, "nav.h and nav.c disagree about the rows");

static int is_layer_row(int row)
{
    return row >= ROW_LAYER0 && row < ROW_COLUMNS;
}

static int row_cells(const tv_nav *n, int row)
{
    if (row == 0) {
        return TV_NAV_MASTER_CELLS;
    }
    if (row == ROW_SLICE_LAYERS) {
        return TV_LAYERS;
    }
    if (row == ROW_SLICE) {
        return TV_SLICE_STEPS;
    }
    if (row == ROW_COLUMNS) {
        return n->columns + (n->columns < TV_COLUMNS ? 1 : 0); /* the "+" cell */
    }
    return TV_NAV_STRIP_CELLS + n->columns;
}

void tv_nav_init(tv_nav *n)
{
    n->row = ROW_COLUMNS - 1; /* the bottom layer is the last layer row */
    n->cell = TV_NAV_STRIP_CELLS;
    n->columns = TV_COLUMNS_MIN;
}

void tv_nav_set_columns(tv_nav *n, int columns)
{
    n->columns = columns < TV_COLUMNS_MIN ? TV_COLUMNS_MIN : columns > TV_COLUMNS ? TV_COLUMNS : columns;
    if (n->cell >= row_cells(n, n->row)) {
        n->cell = row_cells(n, n->row) - 1;
    }
}

int tv_nav_is_master(const tv_nav *n)
{
    return n->row == 0;
}

int tv_nav_is_columns(const tv_nav *n)
{
    return n->row == ROW_COLUMNS;
}

int tv_nav_layer(const tv_nav *n)
{
    return is_layer_row(n->row) ? ROW_COLUMNS - 1 - n->row : -1;
}

int tv_nav_slice_layer(const tv_nav *n)
{
    return n->row == ROW_SLICE_LAYERS ? n->cell : -1;
}

int tv_nav_slice_step(const tv_nav *n)
{
    return n->row == ROW_SLICE ? n->cell : -1;
}

int tv_nav_column(const tv_nav *n)
{
    if (n->row == ROW_COLUMNS) {
        return n->cell < n->columns ? n->cell : -1;
    }
    if (tv_nav_layer(n) >= 0 && n->cell >= TV_NAV_STRIP_CELLS) {
        return n->cell - TV_NAV_STRIP_CELLS;
    }
    return -1;
}

int tv_nav_is_add(const tv_nav *n)
{
    return n->row == ROW_COLUMNS && n->cell >= n->columns;
}

int tv_nav_strip(const tv_nav *n)
{
    return tv_nav_layer(n) >= 0 && n->cell < TV_NAV_STRIP_CELLS ? n->cell : -1;
}

void tv_nav_move(tv_nav *n, int dx, int dy)
{
    if (dx) {
        int c = n->cell + (dx > 0 ? 1 : -1);
        if (c >= 0 && c < row_cells(n, n->row)) {
            n->cell = c;
        }
    }
    if (!dy) {
        return;
    }
    int to = n->row + (dy > 0 ? 1 : -1);
    if (to < 0 || to >= TV_NAV_ROWS) {
        return;
    }
    int from_layer = is_layer_row(n->row);
    int to_layer = is_layer_row(to);
    int cell = n->cell;
    if (from_layer && to == ROW_SLICE) {
        /* the note keys sit over the slots, one to one as far as they go */
        cell = cell >= TV_NAV_STRIP_CELLS ? cell - TV_NAV_STRIP_CELLS : 0;
    } else if (n->row == ROW_SLICE && to_layer) {
        cell = n->cell + TV_NAV_STRIP_CELLS;
    } else if (from_layer && to == ROW_COLUMNS) {
        cell = cell >= TV_NAV_STRIP_CELLS ? cell - TV_NAV_STRIP_CELLS : 0;
    } else if (n->row == ROW_COLUMNS && to_layer) {
        /* the "+" cell has no slot above it: go to the last column */
        cell = (n->cell < n->columns ? n->cell : n->columns - 1) + TV_NAV_STRIP_CELLS;
    }
    /* between the master row and the two slicer rows the cell keeps its number */
    if (cell >= row_cells(n, to)) {
        cell = row_cells(n, to) - 1;
    }
    n->row = to;
    n->cell = cell;
}
