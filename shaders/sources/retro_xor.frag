// @name Retro: XOR patterns
// @type source
// @scale 0.25
// @filter nearest
// @param pix 1 8 2 Pixel size
// @param pattern 0 2 0 Pattern (XOR / AND / sum of squares)
// @param speed -3 3 1 Color speed
// @param hue 0 1 0.6 Hue
// @param bands 1 8 3 Bands
// Munching-squares textures from integer bit tricks on the pixel coordinates, centred on the screen: XOR, AND and the
// sum of squares (rings), looked up in a cycling cosine palette. Rendered at quarter size with hard pixels, so the
// integer work (about five operations) touches only 240x135 pixels. Brightens a little on every beat.
vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5) * u_res / floor(pix + 0.5);
    ivec2 ix = ivec2(floor(p));
    float pt = floor(pattern + 0.5);
    int v;
    if (pt < 0.5)
    {
        v = ix.x ^ ix.y;
    }
    else if (pt < 1.5)
    {
        v = ix.x & ix.y;
    }
    else
    {
        v = (ix.x * ix.x + ix.y * ix.y) >> 3;
    }
    v = v & 63;

    float t = float(v) * (1.0 / 64.0) * floor(bands + 0.5) + u_time * speed * 0.15 + hue;
    vec3 col = 0.5 + 0.5 * cos(6.2831853 * (t + vec3(0.0, 0.33, 0.67)));
    float f = 1.0 - fract(u_beat);
    col *= 0.85 + 0.3 * f * f;
    return vec4(col, 1.0);
}
