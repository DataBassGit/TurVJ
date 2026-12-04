// @name Retro: fire
// @type source
// @scale 0.5
// @param intensity 0 1 1 Source amount
// @param cooling 0 1 0.6 Cooling
// @param wind -1 1 0 Wind
// @param pixsz 2 8 3 Pixel size
// @param palet 0 2 0 Palette
// Classic demo fire: every cell takes the heat of the cell below (with random sideways jitter) minus random cooling; a hot seed row feeds it.
// It feeds on the whole composition (prev), recovering heat as (r+g+b)/3, which is exact for the palette ramp used here. One noise and one prev read per pixel.
vec4 render(vec2 uv)
{
    vec2 vres = floor(u_res / pixsz);
    vec2 cell = floor(uv * vres);
    float fstep = floor(u_time * 30.0);
    vec2 shf = vec2(mod(fstep * 37.0, 256.0), mod(fstep * 17.0, 256.0));
    vec4 r = noise((cell + shf + 0.5) / 256.0);

    // Read the heat from one row below, jittered sideways (wind biases the jitter).
    float dx = floor(r.g * 3.0 - wind * 1.4) - 1.0;
    vec2 sc = (cell + vec2(dx, -1.0) + 0.5) / vres;
    sc.x = clamp(sc.x, 0.5 / vres.x, 1.0 - 0.5 / vres.x);
    sc.y = max(sc.y, 0.5 / vres.y);
    vec3 pc = prev(sc).rgb;
    float h = (pc.r + pc.g + pc.b) * 0.33333;

    // Cool down, then the bottom row is the seed. Zero seed and the flames burn out.
    h -= cooling * 0.07 * r.r;
    if (cell.y < 0.5)
    {
        h = intensity * (0.85 + 0.15 * r.a);
    }

    // 16 heat levels; the rounding is random so slow cooling is not lost to quantisation.
    h = clamp(h, 0.0, 1.0);
    h = min(floor(h * 15.0 + r.b * 0.99) / 15.0, 1.0);

    float c1 = clamp(h * 3.0, 0.0, 1.0);
    float c2 = clamp(h * 3.0 - 1.0, 0.0, 1.0);
    float c3 = clamp(h * 3.0 - 2.0, 0.0, 1.0);
    float pm = floor(palet + 0.5);
    vec3 col = pm < 0.5 ? vec3(c1, c2, c3) : (pm < 1.5 ? vec3(c3, c2, c1) : vec3(c2, c1, c3));
    return vec4(col, 1.0);
}
