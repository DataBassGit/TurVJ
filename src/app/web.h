/* web.h - the built-in web server: remote control and show programming.
 *
 * A small HTTP/1.0-style server on its own thread (one request at a time,
 * "Connection: close"). It serves the page (web/index.html), the state and
 * library as JSON, clip thumbnails, and accepts text commands. Formats and the
 * PIN rule: docs/WEB.md.
 *
 * Threading: the server thread never touches the composition. A command
 * request is handed to the frame loop, which applies it in tv_web_poll() and
 * hands the result back (the request waits at most half a second). State and
 * library documents are snapshots that tv_web_poll() refreshes; the server
 * thread only copies them out under a lock.
 *
 * If the port cannot be opened TurVJ runs without the web interface.
 */
#ifndef TV_WEB_H
#define TV_WEB_H

#include "app.h"

typedef struct tv_web tv_web;

/* Starts the server on `port`, serving files from `web_dir`. Returns NULL
 * (with a line on stderr) if the port is taken or the thread cannot start.
 * `pin_file` (may be NULL): a text file holding the PIN to use, 4 to 8 digits;
 * without it, or if it holds anything else, a random 6-digit PIN is made for
 * this run. */
tv_web *tv_web_start(int port, const char *web_dir, const char *clip_dir, const char *pin_file);
void tv_web_stop(tv_web *w);

/* Call once per frame from the frame loop: applies a waiting command request
 * and refreshes the snapshots (state about 8 times a second, the library when
 * shaders or clips changed). */
void tv_web_poll(tv_web *w, tv_app *app, double now);

/* The PIN a browser must send (digits), for showing on the panel. */
const char *tv_web_pin(const tv_web *w);

#endif
