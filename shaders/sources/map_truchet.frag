// @name Mapping: truchet
// @type source
// @scale 0.5
// @param size 3 30 10 Size
// @param lwidth 0.02 0.35 0.1 Line width
// @param style 0 1 1 Style (bands/arcs)
// @param change 0 1 0.3 Change per beat
// @param huea 0 1 0.55 Hue A (lines)
// @param hueb 0 1 0.95 Hue B (background)
// Truchet tiles: every square cell picks one of two orientations from a noise read, drawn either as diagonal bands (no square
// root) or as quarter-circle arcs (two length calls), in two flat colours. On each beat a share of the cells ("change") turns
// over, always exactly on the beat; the line width gives a small kick.
// One noise read and plain arithmetic per pixel, no trigonometry; half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 q = (uv - 0.5) * vec2(u_aspect, 1.0) * size;
    vec2 c = floor(q);
    vec2 fc = q - c;

    // One read per cell: x = base orientation, y = the moment (in beats, scaled by "change") at which the cell turns over.
    vec4 n = noise((c + 0.5) / 256.0);
    float ver = floor(floor(u_beat) * change + n.y);
    float o = step(0.5, fract(n.x + ver * 0.61803399));
    fc.x = mix(fc.x, 1.0 - fc.x, o);

    float f = 1.0 - fract(u_beat);
    float w = lwidth * (1.0 + 0.2 * f * f);
    float aa = 1.5 * size / u_res.y;
    float d;
    if (style < 0.5)
    {
        d = abs(fc.x - fc.y) * 0.70710678;
    }
    else
    {
        d = min(abs(length(fc) - 0.5), abs(length(fc - 1.0) - 0.5));
    }
    float m = 1.0 - smoothstep(w, w + aa, d);
    vec3 ca = hsv2rgb(vec3(huea, 0.9, 1.0));
    vec3 cb = hsv2rgb(vec3(hueb, 0.85, 0.45));
    return vec4(mix(cb, ca, m), 1.0);
}
