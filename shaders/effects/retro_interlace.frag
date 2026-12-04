// @name Retro: interlace
// @type effect
// @param strength 0 1 0.8 Amount
// @param lineh 1 6 1 Row height (px)
// @param flick 0 1 0.3 Row flicker
// @param fieldb 0 1 0.3 Field brightness diff
// Interlaced video: one field of lines (even or odd) shows the new picture each frame, the other field keeps the previous
// frame from prev(), so moving edges comb. The parity follows u_time at 60 steps per second (it alternates every frame only at a steady 60 fps).
// Caveat: prev() is the whole previous composition, not only this layer. The old field is dimmed by fieldb, each line flickers a little.
// Two picture reads and one noise read per pixel.
vec4 render(vec2 uv)
{
    float lh = floor(lineh + 0.5);
    float ln = floor(uv.y * u_res.y / lh);
    float par = mod(ln, 2.0);
    float fr = floor(mod(u_time, 64.0) * 60.0);
    float fp = mod(fr, 2.0);
    vec4 s = src(uv);
    vec3 pv = prev(uv).rgb;

    // fresh is 1 on the lines of the field drawn this frame, 0 on the lines kept from the last one.
    float fresh = 1.0 - abs(par - fp);
    vec3 col = mix(pv, s.rgb, fresh);
    col = mix(s.rgb, col, strength);
    col *= 1.0 - fieldb * 0.3 * strength * (1.0 - fresh);

    float fl = noise(vec2(mod(ln, 256.0) + 0.5, mod(fr, 256.0) + 0.5) / 256.0).r;
    col *= 1.0 - flick * 0.3 * fl;
    return vec4(clamp(col, 0.0, 1.0), s.a);
}
