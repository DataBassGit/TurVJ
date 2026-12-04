# Known issues

Found in a code review of version 0.1.0 and confirmed by reading the code. None
of them crashes the app or damages a show or its files. They are planned for the
next version.

## Affects playing

- **Freeze during a transition.** Unfreezing (`Select`) shifts the clip clocks
  but not the transition clocks (`trigger_time` in the deck, `nothing_t0` in the
  engine; see `tv_engine_shift_time()`). If you freeze in the middle of a fade
  or wipe, or trigger another column while frozen, the transition is skipped
  after unfreezing and the change is a hard cut. Freezing a settled picture is
  not affected.
- **Web remote can stall for a moment while thumbnails load.** A clip without a
  `.jpg` next to it gets its thumbnail decoded on the web server's only thread
  (`/thumb` in `web.c`), with no cache. While that runs, commands from the page
  (fader, blackout) wait. Clips with a `.jpg` thumbnail, such as the demo pack,
  are not affected.

## Cosmetic

- **Two arrows show as `?` on the panel.** The font atlas (`EXTRA[]` in
  `draw.c`) has the four straight arrows but not `↖` and `↗`, which the
  direction parameter of the `edgescan` effect uses.
- **Cursor jumps back in a grid wider than 8 columns.** Going up from a layer to
  the slicer row and back down lands on a low column and scrolls the grid to the
  left (`tv_nav_move()` in `nav.c`).
- **Text generator label on the web grid does not refresh** after the text is
  changed, until the slot is redrawn for another reason (the redraw key in
  `renderSlot()` in `web/index.html` leaves out the text).
- **Clip folders by name prefix sit at the top level of the browser**, next to
  Generators, when the clip folder itself has more clips than fit on one page,
  instead of inside "Clips".
- **A clip with a file name that is not valid UTF-8** shows a garbled name on
  the web remote and cannot be triggered from there.

## Limits, not faults

- The parameters and the text of a generator can be edited from the web remote
  only while it is playing.
- Folders inside the clip folder that are symbolic links are not listed.
- If the launcher is killed by a signal, Wi-Fi power saving stays off until the
  next start or reboot.
- On battery without a display connected, the handheld can go to sleep after
  10 minutes without a button press (see DESIGN.md).

## Hardening for later

- `retro_rocks.frag` calls `atan(d.y, d.x)` without a small offset; exactly at
  the centre of a rock the result is undefined in GLSL ES.
- The app relies on the default "C" numeric locale for reading and writing
  numbers and does not set it explicitly.
- `tv_web_stop()` does not free the shader thumbnails (only at exit).
- Removing the last column while a slot in it is still fading out leaves the
  layer's `previous` index one past the end. It is only compared, never used as
  an index.
