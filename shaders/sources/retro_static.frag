// @name Retro: grain
// @type source
// @scale 0.5
// @filter nearest
// @param grain 1 8 1 Grain size
// @param contrast 0.3 3 1.3 Contrast
// @param bars 0 1 0.5 Noise bars
// @param roll -3 3 0.6 Scrolling
// @param color 0 1 0 Colorfulness
// TV static: one noise read per grain cell, the lookup jumps to a new place 30 times a second. Optional sync bars (dark
// bands drifting upwards plus a brightness streak per scan row, one more noise read) and a soft band that rolls
// vertically. Mono or colour. Two texture reads per pixel at half size; the 256 texel tile repeats, which static hides.
vec4 render(vec2 uv)
{
    vec2 cell = floor(uv * u_res / grain);
    float tk = mod(floor(u_time * 30.0), 251.0);
    vec4 n = noise((cell + vec2(tk * 37.0, tk * 91.0) + 0.5) / 256.0);
    vec4 rn = noise(vec2(tk * 3.0 + 0.5, cell.y + 0.5) / 256.0);

    vec3 base = mix(vec3(n.x), n.rgb, color);
    base = clamp(0.5 + (base - 0.5) * contrast, 0.0, 1.0);

    // Sync bars and a streak per row.
    float nb = step(0.88, fract(uv.y * 3.0 - u_time * 0.4 + rn.y * 0.05));
    base *= 1.0 + bars * (rn.x - 0.5) * 1.2;
    base *= 1.0 - bars * 0.65 * nb;

    // Rolling hum band.
    float rb = fract(uv.y + u_time * roll * 0.1);
    float hb = smoothstep(0.0, 0.1, rb) * (1.0 - smoothstep(0.1, 0.35, rb)) * step(0.01, abs(roll));
    base = base * (1.0 - 0.5 * hb) + 0.2 * hb;

    return vec4(clamp(base, 0.0, 1.0), 1.0);
}
