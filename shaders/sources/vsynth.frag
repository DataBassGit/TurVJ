// @name Video synth
// @type source
// @scale 0.5
// @param freqa 0.5 40 6 Frequency A
// @param freqb 0.5 40 3 Frequency B
// @param xmod 0 2 0.5 Modulation A←B
// @param shape 0 1 0.2 Wave shape
// @param drift 0 2 0.3 Speed
// @param tint 0 1 0.1 Color
// @param fback 0 0.97 0.6 Feedback
// @param fzoom -1 1 0.2 Feedback zoom
// A virtual analog video synthesizer in one patch: two ramp oscillators
// (A horizontal, B vertical), B frequency-modulating A, a wave shaper that goes
// from sine to hard-clipped square, a three-gun colorizer, and video feedback
// (a camera looking at its own monitor). Six trig calls and one texture read
// per pixel, so it renders at half size.
vec4 render(vec2 uv)
{
    vec2 pos = uv - 0.5;
    pos.x *= u_aspect;
    float ph = u_time * drift;

    // Wave shaper: drive the sine into a clipper. 1 = sine, high = square.
    float drive = 1.0 + shape * shape * 30.0;

    // Oscillator B runs down the screen; oscillator A across it. B is patched
    // into A's frequency input, which bends A's bars into waves.
    float ob = clamp(sin(6.2832 * (pos.y * freqb + ph * 0.37)) * drive, -1.0, 1.0);
    float oa = clamp(sin(6.2832 * (pos.x * freqa + ob * xmod - ph)) * drive, -1.0, 1.0);

    // Mixer: sum of both as the "voltage"; their product (ring modulation)
    // is sent to the colorizer's phase.
    float volt = 0.5 + 0.25 * (oa + ob);

    // Colorizer: one cosine per colour gun, phases spread by `tint`.
    vec3 guns = vec3(0.0, 0.33, 0.67) * (0.3 + tint);
    vec3 col = 0.5 + 0.5 * cos(6.2832 * (volt * (0.5 + tint) + tint + guns) + oa * ob);

    // Video feedback: the previous frame, slightly zoomed and rotated, with a
    // little colour bleed between the guns. max() keeps the loop stable: the
    // picture can hold, never run away.
    vec2 fq = uv - 0.5;
    float rot = fzoom * 0.03;
    fq = vec2(fq.x - fq.y * rot, fq.y + fq.x * rot) * (1.0 - fzoom * 0.06) + 0.5;
    vec3 fb = prev(fq).rgb;
    fb = fb * 0.85 + fb.gbr * 0.15;
    float keep = (0.55 + 0.44 * fback) * step(0.001, fback);
    col = max(col * (1.0 - 0.5 * fback), fb * keep);

    // Scan lines of the "monitor".
    col *= 0.92 + 0.08 * sin(uv.y * u_res.y * 3.1416);
    return vec4(col, 1.0);
}
