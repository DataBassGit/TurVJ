// @name Retro: VHS
// @type effect
// @prepare
// @param bleed 0 1 0.5 Color blur
// @param tracking 0 1 0.5 Tracking
// @param snow 0 1 0.4 Noise
// @param wobble 0 1 0.4 Tape wobble
// @param satur 0 2 0.85 Sat
// Worn VHS tape: colour smeared to the right while the brightness stays sharp, a tracking band that rolls up the picture
// tearing lines and filling with snow, head-switching noise at the bottom and a slight tape wobble. Kept short on purpose:
// on the Mali-G31 every extra term here cost several milliseconds (dropout streaks and a final clamp were measured and removed).
// Two picture reads and one noise read per pixel. The per-line randomness (jitter, tear) is a cheap arithmetic hash of the
// line number and a 30 Hz time slot, the band position, tape sway and grain offsets are worked out once per frame in prepare().

#ifdef TV_VERTEX

// k0 = band position, tape sway, hash seed of this 30 Hz slot    k1 = grain offset (xy)
void prepare()
{
    float tt = mod(u_time, 100.0);
    float sway = abs(fract(tt * 0.31) - 0.5) + abs(fract(tt * 0.73 + 0.3) - 0.5) - 0.5;
    k0 = vec4(fract(tt * 0.1), sway, fract(floor(tt * 30.0) * 0.7548777), 0.0);
    k1 = vec4(fract(tt * 7.31), fract(tt * 3.17), 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec3 w = vec3(0.299, 0.587, 0.114);

    // One pseudo-random value per tape line (240 lines) and time slot; the other values are different frequencies of it.
    float row = floor(uv.y * 240.0);
    float h = fract(row * 0.6180339 + k0.z);
    h = fract((h + 0.31) * (h + 0.57) * 91.7);
    float tear = fract(h * 7.31 + 0.37) - 0.5;

    // Tracking band rolling up, and the head-switching zone in the bottom lines.
    float bd = abs(fract(uv.y - k0.x + 0.5) - 0.5);
    float bt = clamp(1.0 - bd * 14.285714, 0.0, 1.0);
    float band = bt * bt * tracking;
    float head = clamp(1.0 - uv.y * 25.0, 0.0, 1.0) * tracking;

    // Slow sway, fast jitter per line, tearing inside the band and the head zone.
    float ox = (h - 0.5) * 0.0025 * wobble + k0.y * 0.004 * wobble * uv.y;
    ox += band * (tear * 0.12 + 0.012);
    ox += head * (tear * 0.08 + 0.02 * head);

    // Chroma bleed: the colour of a second read leaning left is mixed in, the brightness is kept from the sharp read.
    float x = uv.x + ox;
    vec4 c0 = src(vec2(x, uv.y));
    vec3 c2 = src(vec2(x - bleed * 0.015, uv.y)).rgb;
    vec3 avg = (c0.rgb + 2.0 * c2) * 0.33333334;
    // satur scales the colour difference around the sharp brightness
    float y0 = dot(c0.rgb, w);
    vec3 col = y0 + (avg - dot(avg, w)) * satur;

    // Snow: a light grain everywhere, solid static inside the band and the head zone.
    float g = noise(uv * (u_res * 0.00390625) + k1.xy).r;
    col += (g - 0.5) * 0.3 * snow;
    float wh = clamp((band + head) * snow * 1.5, 0.0, 1.0);
    col = mix(col, vec3(g * 1.1), wh * 0.75);

    return vec4(col, c0.a);
}

#endif
