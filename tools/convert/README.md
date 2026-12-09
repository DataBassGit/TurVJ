# TurVJ clip converter

Converts any video (ProRes, H.264, MKV, ...) into what the TurVJ handheld plays: **HAP** (`.mov`, DXT1, decoded by the GPU), no audio, exact 16:9. For every clip it also writes a 160x90 JPEG thumbnail (taken from the middle of the clip) with the same base name.

Needs Windows PowerShell 5.1 (built into Windows 10/11) and `ffmpeg` + `ffprobe` with the `hap` encoder. They are looked up on `PATH`, then in `F:\ffmpeg\bin`, then next to the script. No Python needed.

## Use

**Drag and drop:** drop files and/or folders onto `turvj-convert.bat`. Double-click it to be asked for a folder. The window stays open at the end.

**With cropping:** `turvj-convert-crop.bat` is the same with `-Crop` switched on; drop files or folders onto it.

**Command line:**

```
turvj-convert.bat "D:\footage\my clips"
turvj-convert.bat clip1.mp4 clip2.mov -Size 720
turvj-convert.bat "D:\footage" -Recurse -Fps 0 -OutDir E:\turvj-out
powershell -NoProfile -ExecutionPolicy Bypass -File turvj-convert.ps1 "D:\footage" -Format hap_alpha
```

Folders are scanned non-recursively (unless `-Recurse`) for `mov mp4 mkv avi m4v mxf webm mpg wmv`. Files named explicitly are always converted.

Output goes to `-OutDir`, by default a `TurVJ` subfolder next to the first input (inside it, if the input is a folder). Sources are never overwritten. An output that already exists and is newer than its source is skipped, unless `-Force`. (Changing `-Size`/`-Format` does not re-encode existing outputs by itself: use `-Force`.)

## Options

| Option | Default | Meaning |
|---|---|---|
| `-OutDir <path>` | `<input>\TurVJ` | Output folder |
| `-Size 360\|540\|720` | `540` | 640x360, 960x540, 1280x720. Scaled to fit, black bars to exact 16:9, aspect kept |
| `-Fps <n>` | `0` | Output frame rate; `0` keeps the source rate |
| `-Format hap\|hap_alpha\|hap_q` | `hap` | Hap (DXT1), Hap Alpha (DXT5, for transparency; padding is transparent), Hap Q (DXT5-YCoCg, best quality, twice the data) |
| `-Chunks <n>` | `1` | HAP encoder chunk count |
| `-Crop` | off | Cut away black bars baked into the picture (letterbox, pillarbox) before scaling. Only where they are plainly bars: black on one axis only, about equal on both sides, at nine places along the clip. A picture that is smaller on both axes (a figure on black) is left alone. What was cut is printed for every clip |
| `-Recurse` | off | Scan folders recursively |
| `-Force` | off | Overwrite existing outputs |

Exit code is 0 if nothing failed, 1 otherwise. A failed clip does not stop the batch and leaves no partial file. A summary (converted / skipped / failed, total size) is printed at the end. Messages are in English.

## Size and data rate

HAP is not strongly compressed, so the data rate is what limits layering. The handheld's SD card reads about 20 MB/s. The script prints the MB/s of every clip (1 MB = 1 000 000 B) and warns above 8 MB/s.

| `-Size` | Resolution | Worst case at 30 fps |
|---|---|---|
| 360 | 640x360 | about 3.4 MB/s |
| 540 | 960x540 | about 7.5 MB/s |
| 720 | 1280x720 | about 13.4 MB/s |

Simple footage compresses below that. Above 8 MB/s a clip may only play alone, not layered with others. Short loops get cached in RAM, so they are less of a problem. `hap_q` roughly doubles the rate.

## On the device

Copy the `.mov` files together with their `.jpg` thumbnails into `/mnt/games/TurVJ/clips` (thumbnails go alongside the clips).
