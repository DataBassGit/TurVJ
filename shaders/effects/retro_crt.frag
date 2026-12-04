// @name Retro: CRT monitor
// @type effect
// @param curv 0 1 0.35 Curvature
// @param scan 0 1 0.5 Scanlines
// @param mask 0 1 0.4 RGB mask
// @param flick 0 1 0.2 Flicker
// @param vign 0 1 0.5 Vignette
// CRT monitor: barrel distortion, scanlines that bend with the glass, RGB aperture stripes, vignette and a slight brightness flicker.
// Two texture reads and one sin per pixel, effect runs at full size but stays light.
vec4 render(vec2 uv)
{
    vec2 d = uv * 2.0 - 1.0;
    float kk = curv * 0.2;
    d *= 1.0 / (1.0 + kk * 0.5);
    d *= 1.0 + kk * vec2(d.y * d.y, d.x * d.x);
    vec2 du = d * 0.5 + 0.5;
    float inside = step(0.0, du.x) * step(du.x, 1.0) * step(0.0, du.y) * step(du.y, 1.0);
    vec4 s = src(du);
    vec3 col = s.rgb;

    // Scanlines: a bright core and a dark gap every 3 pixels.
    float sl = abs(fract(du.y * u_res.y / 3.0) - 0.5) * 2.0;
    col *= 1.0 - scan * 0.7 * smoothstep(0.4, 1.0, sl);

    // Aperture mask: red, green and blue columns, compensated so the average brightness stays.
    float p = mod(floor(uv.x * u_res.x), 3.0);
    vec3 m = vec3(p < 0.5 ? 1.0 : 0.35, abs(p - 1.0) < 0.5 ? 1.0 : 0.35, p > 1.5 ? 1.0 : 0.35);
    col *= mix(vec3(1.0), m * 1.76, mask);

    // Vignette and flicker.
    col *= clamp(1.0 - vign * 0.35 * dot(d, d), 0.0, 1.0);
    float fr = noise(vec2(mod(floor(u_time * 50.0), 256.0) + 0.5, 0.5) / 256.0).r;
    col *= 1.0 - flick * 0.12 * fr;
    col *= 1.0 + flick * 0.05 * sin(uv.y * 4.0 - u_time * 2.0);
    return vec4(clamp(col, 0.0, 1.0) * inside, s.a);
}
