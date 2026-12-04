/* outmode.h - the video mode of the show output, when the operator forces one.
 *
 * Left alone, the compositor picks the mode of an external display, and on the
 * handheld that choice is not dependable (a projector may come up in a mode it
 * shows badly, or in a different one after every plug). TurVJ therefore lets
 * the operator name a mode, keeps it in a file - one line per monitor, since a
 * mode that suits one monitor may show nothing on another - and asks the
 * compositor for it whenever that monitor appears. The asking is done by the wlr-randr program
 * (app/app.c); this file is the part that needs no display: reading wlr-randr's
 * list of modes, choosing the mode nearest to the wanted one, and the text form
 * of the setting.
 *
 * Pure C, unit-tested (tests/test_outmode.c).
 */
#ifndef TV_OUTMODE_H
#define TV_OUTMODE_H

#define TV_OUTMODE_MAX 48

typedef struct {
    int w, h;
    float hz;      /* as wlr-randr prints it, e.g. 59.939999 */
    int current;   /* the display is in this mode now */
    int preferred; /* the display's own favourite */
} tv_outmode;

/* The connector name inside a display name as SDL and wlr-randr give it:
 * "Eizo CG3100X 0x01 (HDMI-A-1)" -> "HDMI-A-1". A name without brackets is
 * copied whole. Always NUL-terminates. */
void tv_outmode_connector(const char *display_name, char *out, int out_len);

/* Reads the modes of `connector` from the text wlr-randr prints. Modes that
 * differ only in a refresh rate rounding to the same whole number are listed
 * once (the first, but "current" and "preferred" are carried over). Returns the
 * number of modes written, 0 if the connector is not in the text. */
int tv_outmode_parse(const char *text, const char *connector, tv_outmode *out, int max);

/* Index of the mode to use for a wanted w x h at hz: the same size with the
 * nearest refresh rate. -1 if the display has no mode of that size. */
int tv_outmode_pick(const tv_outmode *modes, int n, int w, int h, float hz);

/* The setting's text form: "1920x1080@60.000000", or "auto" (w = h = 0).
 * tv_outmode_setting_parse returns 0, or -1 on text that is neither (the
 * outputs are then zero, which means auto). */
int tv_outmode_setting_parse(const char *text, int *w, int *h, float *hz);
void tv_outmode_setting_write(int w, int h, float hz, char *out, int out_len);

/* The monitor inside a display name, without its connector:
 * "Eizo CG3100X 0x01 (HDMI-A-1)" -> "Eizo CG3100X 0x01". Always NUL-terminates. */
void tv_outmode_monitor(const char *display_name, char *out, int out_len);

/* The file of settings. Each line is a setting, then optionally a blank and
 * the monitor it is for:
 *
 *     1280x720@60.000000
 *     1920x1080@60.000000 Eizo CG3100X 0x01
 *
 * The line without a monitor is for every monitor that has no line of its own.
 * tv_outmode_file_find gives the setting for `monitor` and returns 2 if it came
 * from the monitor's own line, 1 from the general line, 0 if there is neither
 * (the outputs are then zero: leave the mode alone).
 * tv_outmode_file_set writes into `out` the same file with the line for
 * `monitor` ("" = the general line) replaced or added; -1 if it does not fit. */
int tv_outmode_file_find(const char *text, const char *monitor, int *w, int *h, float *hz);
int tv_outmode_file_set(const char *text, const char *monitor, int w, int h, float hz, char *out, int out_len);

#endif
