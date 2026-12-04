# Writing shaders for TurVJ

Every generator ("source") and every effect is one text file in
`shaders/sources/` or `shaders/effects/` (on the device:
`/opt/turvj/shaders/...`, plus the user's own in `~/TurVJ/shaders/...`).
TurVJ watches these folders: saving a file reloads it within a second. If the
new version does not compile, the last working version keeps running and the UI
shows the compiler's message; the output is never blanked by a broken shader.

## File format

A header of `// @` comment lines, then GLSL ES 3.00 code that defines
`vec4 render(vec2 uv)`.

```glsl
// @name Plazma
// @type source
// @scale 0.5
// @param speed 0 3 1 Rychlost
// @param hue 0 1 0 Barva
vec4 render(vec2 uv)
{
    ...
    return vec4(rgb, 1.0);
}
```

| Line | Meaning |
|---|---|
| `// @name Text` | Name shown in the UI. Default: the file name. |
| `// @type source` or `effect` | A source makes a picture from nothing; an effect changes its input. Default: source. |
| `// @scale 0.5` | Sources only: render at this fraction (0.125 to 1) of the composition size and scale up. Default 1. |
| `// @filter nearest` | Sources only: scale the reduced picture up with hard pixels instead of smoothing. For pixel art. Default: `linear`. |
| `// @text` | Sources only: a text generator. `src()` is then the slot's text as a picture, see "Text generators". |
| `// @prepare` | The file also defines `void prepare()`, run once per frame, see "Once per frame". |
| `// @param name min max default Label` | A float parameter, at most 8. Use it in the code by its name. The label is optional. Every parameter is a live control: it can be turned from the panel and mapped to a MIDI fader or knob. |

The header ends at the first line that is not a comment or blank.

## What `render` can use

| Name | Type | Meaning |
|---|---|---|
| `uv` (argument) | `vec2` | Position in the frame, 0..1, origin bottom-left |
| `u_time` | `float` | Seconds since TurVJ started |
| `u_beat` | `float` | Beats since the tempo was set; `fract(u_beat)` is the position inside the beat |
| `u_res` | `vec2` | Size of the target being rendered, in pixels |
| `u_aspect` | `float` | Width / height of the composition (16:9 = 1.778) |
| your parameters | `float` | Each `@param`, by its name, in its declared range |
| `src(vec2 p)` | `vec4` | Effects only: the input picture at `p` (clamped at the edges) |
| `noise(vec2 p)` | `vec4` | A 256x256 tile of random values 0..1 in four channels, repeating, bilinear |
| `prev(vec2 p)` | `vec4` | The previous finished frame of the whole composition (video feedback). One texture read. |

`render` returns straight (not premultiplied) RGBA. Sources normally return
alpha 1; an alpha below 1 lets lower layers show through. Effects should pass
the input alpha on unless changing it is the point.

Default precision is `highp float`. Do not write `#version`, `precision`,
`main`, or declare the uniforms above: TurVJ adds them. Names that start with
`tv_` are TurVJ's own (the layer's gain and transition mask, added after your
code); do not use them. Compiler errors are
reported with the line numbers of your file.

## Text generators

A source with `// @text` shows the text stored in its slot (typed in the web
interface; `|` starts a new line, at most 4 lines, 95 bytes; an empty text
shows "TurVJ"). TurVJ draws the text in bold DejaVu Sans, about 150 pixels
high (smaller for long texts, the picture is at most 2048 wide), into a
one-channel picture with a 12 pixel empty margin, lines centred:

| Name | Meaning |
|---|---|
| `src(p).r` | Coverage of the letters at `p` (0..1 over the text picture, origin bottom-left): 1 inside a letter |
| `u_tex` | The same picture as a sampler with mip levels, first row on top: `texture(u_tex, vec2(p.x, 1.0 - p.y), bias)` reads a blurred copy (outlines, glows) |
| `u_text` | `vec4`: width and height of the text picture in pixels, number of lines, characters in the longest line |

Return the coverage as alpha and the layer lies over the ones below with the
Alpha blend. `shaders/sources/text.frag` is the built-in one, with ten animation
presets; copy it to `~/TurVJ/shaders/sources/` under another name to make your own.

## Once per frame: `prepare()`

Whatever is the same for every pixel (which preset is chosen, where the text
stands, a colour computed from parameters) costs as much per pixel as anything
else if it is written in `render()`: the text generator took 80 ms a frame that
way and 7 ms after this. A file with `// @prepare` is compiled twice, once with
`TV_VERTEX` defined:

```glsl
// @prepare
// @param hue 0 1 0 Barva
#ifdef TV_VERTEX
void prepare()                 // once per frame
{
    k0 = vec4(0.5 + 0.5 * cos(6.2832 * (hue + vec3(0.0, 0.33, 0.67))), 1.0);
}
#else
vec4 render(vec2 uv)           // once per pixel
{
    return k0 * src(uv).r;
}
#endif
```

`prepare()` may write the five `vec4` values `k0` .. `k4` (they start as 0);
`render()` reads them. `prepare()` can use the parameters, `u_time`, `u_beat`,
`u_res`, `u_aspect`, `u_text` and `noise()`, but not `src()`, `prev()` or `uv`.

## Performance: what this GPU can afford

Measured on the Mali-G31 of the RG35XX Plus, one full-frame pass:

| Per pixel | 960x540 | 480x270 (`@scale 0.5`) |
|---|---|---|
| one texture read | 1.3 ms | 0.4 ms |
| 9 texture reads | 4.0 ms | 1.0 ms |
| 4 `sin` + a cosine palette | 8.2 ms | 2.1 ms |
| 12 `sin`-hash noise lookups | 30.7 ms | 7.7 ms |

A whole frame has 16.7 ms at 60 fps and 33 ms at 30 fps, shared by all layers.
Rules that follow:

- Count trigonometric and `pow`/`exp` calls per pixel. More than about six: use
  `@scale 0.5` or lower.
- Never build noise from `fract(sin(dot(...)))`. Use `noise()`, one texture read.
- No loops over more than about 8 texture reads. No ray marching.
- Effects always run at full composition size, so keep them to a few texture
  reads and a little arithmetic.
