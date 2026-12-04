# Acknowledgements

TurVJ stands on other people's work.

- **[Handtop](https://github.com/junsulee119/handtop)** by junsulee119 (MIT):
  the Debian desktop for the RG35XX H that TurVJ runs on. The SD card image
  published with TurVJ is Handtop with TurVJ added; all credit for the system
  goes there. The camera driver script follows Handtop's recipe for building
  extra kernel modules.
  Handtop's license, with its copyright notice, is in
  [licenses/Handtop-MIT.txt](licenses/Handtop-MIT.txt).
- **[ROCKNIX](https://github.com/ROCKNIX/distribution)**: the kernel, U-Boot,
  firmware and the RG35XX Plus device trees.
- **[HAP](https://hap.video/)** by Vidvox and Tom Butterworth: the codec and
  its public specification. TurVJ's HAP parser and Snappy decompressor are
  written from the specifications.
- **FFmpeg**: demuxing and software decoding. The DXV 3 frame layout is not
  published by Resolume; `src/core/dxv.c` is implemented after the description
  in FFmpeg's `libavcodec/dxv.c` by Vittorio Giovara and Paul B Mahol.
- **SDL2**, **Mesa / Panfrost**, **FreeType**, **ALSA**, **DejaVu fonts**.
- **Resolume**: the grid of layers and columns is the way VJs already think,
  and TurVJ borrows that way of working. TurVJ is not affiliated with Resolume;
  DXV is their codec.
- The demo clips are cut from films in the public domain: NASA, the
  [Prelinger Archives](https://archive.org/details/prelinger) and films of the
  US government, all found on the Internet Archive. Every loop is listed with
  its source in the demo pack's `CREDITS.md`.

The code was written by an AI (Claude, by Anthropic) under the direction of
Jan Turek, who designed it, tested it on the hardware and decided what it
should be.
