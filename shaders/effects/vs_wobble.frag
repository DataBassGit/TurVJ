// @name Synth: row split
// @type effect
// @param depth 0 0.3 0.05 Depth
// @param wfreq 0.5 30 4 Frequency
// @param wrate 0 4 1 Speed
// @param lift 0 0.3 0.05 Lift by brightness
// @param tear 0 1 0 Tearing
// Scan-line displacement in the spirit of a raster scan processor: every line
// is pushed sideways by an oscillator, and lifted by the brightness of the
// picture itself; `tear` adds random per-line sync errors. Two reads and one
// sine per pixel.
vec4 render(vec2 uv)
{
    // Oscillator along the vertical axis moves whole lines left and right.
    float osc = sin(6.2832 * (uv.y * wfreq + u_time * wrate * 0.5));
    // Sync errors: a random offset per line group that changes over time.
    float line = floor(uv.y * 90.0);
    float jit = noise(vec2(line + 0.5, floor(u_time * 12.0) + 0.5) / 256.0).r - 0.5;
    float dx = osc * depth + jit * tear * 0.2;
    // Brightness lifts the line upward (read once at the displaced position).
    float luma = dot(src(vec2(uv.x + dx, uv.y)).rgb, vec3(0.299, 0.587, 0.114));
    vec2 q = vec2(uv.x + dx, uv.y - luma * lift);
    vec4 col = src(q);
    return vec4(col.rgb, col.a);
}
