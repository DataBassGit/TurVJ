/* deck.h - the composition: what is in the grid and how the layers are mixed.
 *
 * The model follows Resolume Arena: a grid of TV_LAYERS rows (layers, bottom
 * layer = index 0) and TV_COLUMNS columns. Each cell (slot) holds a clip file,
 * a generator shader, or nothing. Triggering a slot makes it the layer's
 * content; the previous content fades out over the layer's transition time.
 * Each layer has opacity, a blend mode, a crossfader side and up to
 * TV_LAYER_FX effects; the master has opacity, a crossfader, effects, blackout
 * and freeze.
 *
 * The grid starts with TV_COLUMNS_MIN columns; more are added one at a time,
 * up to TV_COLUMNS. `columns` is how many exist; every column index given to
 * the functions below must be below it.
 *
 * This module is the state and its rules only. It does not render and does
 * not open files: the engine reads it every frame, the UI and MIDI change it
 * through the functions below. Pure C, unit-tested (tests/test_deck.c).
 */
#ifndef TV_DECK_H
#define TV_DECK_H

#define TV_LAYERS 4
#define TV_COLUMNS 32    /* the most a grid can grow to */
#define TV_COLUMNS_MIN 8 /* a new grid; also the fewest it can shrink to */
#define TV_LAYER_FX 2
#define TV_MASTER_FX 2
#define TV_FX_PARAMS 8
#define TV_NAME_LEN 64
#define TV_TEXT_LEN 96

/* Parameter values are stored normalised (0..1). This value means "not set:
 * use the default declared in the shader file". */
#define TV_PARAM_DEFAULT (-1.0f)

typedef enum {
    TV_BLEND_ALPHA = 0, /* normal: covers what is below according to opacity */
    TV_BLEND_ADD,
    TV_BLEND_SCREEN,
    TV_BLEND_MULTIPLY,
    TV_BLEND_SUBTRACT,
    TV_BLEND_LIGHTEN,
    TV_BLEND_DARKEN,
    TV_BLEND_DIFFERENCE, /* needs GL_EXT_shader_framebuffer_fetch */
    TV_BLEND_LUMAKEY,    /* covers like Alpha, but the layer's dark parts are transparent */
    TV_BLEND_CHROMAKEY,  /* covers like Alpha, but the layer's green parts are transparent */
    TV_BLEND_COUNT
} tv_blend;

/* Short name of a blend mode for the UI. */
const char *tv_blend_name(tv_blend b);

/* How a layer's outgoing content gives way to the incoming one. FADE is the
 * plain crossfade. The numbers 1..TV_XITION_GLITCH are also the `tv_xmode`
 * values of the GLSL mask in gfx/xition_glsl.h: do not reorder. DIP is done by
 * the engine on the CPU (outgoing falls to nothing, then the incoming rises). */
typedef enum {
    TV_XITION_FADE = 0,
    TV_XITION_WIPE,
    TV_XITION_WIPE_V,
    TV_XITION_DIAGONAL,
    TV_XITION_IRIS,
    TV_XITION_CLOCK,
    TV_XITION_BLINDS,
    TV_XITION_CHECKER,
    TV_XITION_DISSOLVE,
    TV_XITION_BLOCKS,
    TV_XITION_GLITCH,
    TV_XITION_DIP,
    TV_XITION_COUNT
} tv_xition;

/* Short label for the panel (at most 8 characters), "?" if out of range. */
const char *tv_xition_name(tv_xition x);

/* Stable ASCII token for files and commands ("fade", "wipe", "wipev", "diagonal", "iris", "clock", "blinds",
 * "checker", "dissolve", "blocks", "glitch", "dip") and the reverse. An unknown or NULL token gives FADE. */
const char *tv_xition_id(tv_xition x);
int tv_xition_from_id(const char *id);

typedef enum { TV_SLOT_EMPTY = 0, TV_SLOT_CLIP, TV_SLOT_SOURCE } tv_slot_kind;

typedef struct {
    tv_slot_kind kind;
    char name[TV_NAME_LEN];     /* clip: file name in the clip folder; source: shader file name */
    float params[TV_FX_PARAMS]; /* source: normalised 0..1, or TV_PARAM_DEFAULT */
    char text[TV_TEXT_LEN];     /* source that shows text (a "@text" shader): what it says; "" = "TurVJ" */
} tv_slot;

typedef struct {
    char name[TV_NAME_LEN]; /* effect shader file name; "" = no effect */
    int enabled;
    float params[TV_FX_PARAMS]; /* normalised 0..1, or TV_PARAM_DEFAULT */
} tv_fx;

typedef enum { TV_XFADE_NONE = 0, TV_XFADE_A, TV_XFADE_B } tv_xfade_side;

typedef struct {
    tv_slot slots[TV_COLUMNS];
    int active;          /* column playing, -1 = none */
    int previous;        /* column fading out, -1 = none */
    double trigger_time; /* when `active` was triggered (seconds) */
    float opacity;       /* 0..1 */
    tv_blend blend;
    tv_xfade_side side;
    float transition; /* seconds of crossfade on trigger, 0..5 */
    tv_xition xition; /* how the content changes over those seconds */
    int bypass;       /* 1 = layer muted */
    int serial;       /* increases on every trigger/clear; lets the engine notice */
    tv_fx fx[TV_LAYER_FX];
} tv_layer;

typedef struct {
    tv_layer layers[TV_LAYERS];
    int columns;     /* columns in use, TV_COLUMNS_MIN..TV_COLUMNS */
    float master;    /* 0..1 */
    float crossfade; /* 0 = side A only, 1 = side B only, 0.5 = both full */
    int blackout, freeze;
    int slice;        /* beat slicer: 0 = off, else the note that repeats as its divisor (1, 2, 4 .. 32) */
    int slice_layers; /* bit i set = the slicer covers layer i */
    tv_fx master_fx[TV_MASTER_FX];
    float bpm;
} tv_deck;

/* Empty grid of TV_COLUMNS_MIN columns, all layers at full opacity, alpha blend, 0.5 s transition,
 * master 1, crossfader centred, 120 BPM, every parameter at its default. */
void tv_deck_init(tv_deck *d);

/* Triggers a slot at time `now`. An empty slot does nothing and returns 0;
 * otherwise the slot becomes active, the former one starts fading, and 1 is
 * returned. Re-triggering the active slot restarts it. Out-of-range = 0. */
int tv_deck_trigger(tv_deck *d, int layer, int column, double now);

/* Stops the layer: its content fades out over the transition time. */
void tv_deck_clear_layer(tv_deck *d, int layer, double now);

/* Makes `column` the whole picture: every layer that has something there is
 * triggered, and every layer that has nothing there is stopped (it fades out
 * over its transition time), so nothing of another column stays on air. A
 * column with nothing in it therefore plays black, which is the pause between
 * two songs. Returns the number of layers triggered or stopped. */
int tv_deck_trigger_column(tv_deck *d, int column, double now);

/* Progress of the layer's crossfade at `now`: 0 = just triggered, 1 = done.
 * When it reaches 1 the engine may release the previous content; call
 * tv_deck_end_transition() then. */
float tv_deck_transition_progress(const tv_deck *d, int layer, double now);
void tv_deck_end_transition(tv_deck *d, int layer);

/* The layer's opacity after bypass and the crossfader, before the master
 * (the master is applied to the finished composition). 0..1. */
float tv_deck_layer_gain(const tv_deck *d, int layer);

/* Setters clamp their argument to the valid range. */
void tv_deck_set_opacity(tv_deck *d, int layer, float v);
void tv_deck_set_master(tv_deck *d, float v);
void tv_deck_set_crossfade(tv_deck *d, float v);
void tv_deck_set_transition(tv_deck *d, int layer, float seconds);
void tv_deck_set_bpm(tv_deck *d, float bpm);

/* Sets the layer's transition kind; a value outside 0..TV_XITION_COUNT-1 gives FADE. */
void tv_deck_set_xition(tv_deck *d, int layer, int kind);

/* Steps the blend mode forward (dir > 0) or back, wrapping. */
void tv_deck_cycle_blend(tv_deck *d, int layer, int dir);

/* Puts content into a slot (name is copied, truncated to TV_NAME_LEN-1).
 * kind = TV_SLOT_EMPTY clears it. Parameters reset to TV_PARAM_DEFAULT. */
void tv_deck_set_slot(tv_deck *d, int layer, int column, tv_slot_kind kind, const char *name);

/* Adds a column at the right end. Returns its index, or -1 if the grid is
 * already TV_COLUMNS wide. */
int tv_deck_add_column(tv_deck *d);

/* Removes the last column if all its slots are empty and more than
 * TV_COLUMNS_MIN exist. Returns 1 if it was removed. */
int tv_deck_remove_column(tv_deck *d);

/* Makes the grid at least `columns` wide (clamped to the valid range); never
 * narrows it. For loading: a file may name columns before saying how many. */
void tv_deck_want_columns(tv_deck *d, int columns);

/* Sets the text of a slot (copied, cut to TV_TEXT_LEN-1 bytes at a character
 * boundary; control characters become spaces). Only text generators show it.
 * tv_deck_set_slot() clears it. */
void tv_deck_set_text(tv_deck *d, int layer, int column, const char *text);

#endif
