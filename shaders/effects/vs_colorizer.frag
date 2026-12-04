// @name Synth: colorizer
// @type effect
// @param bands 0.2 6 1.5 Band count
// @param spread 0 1 0.33 Color spacing
// @param cphase 0 1 0 Phase
// @param crate 0 2 0.2 Speed
// @param amount 0 1 1 Degree
// Analog colorizer: the brightness of the input is the control voltage of
// three phase-shifted colour oscillators, like running a black-and-white
// camera through a video synth's colorizer. One read, three cosines.
vec4 render(vec2 uv)
{
    vec4 inp = src(uv);
    float volt = dot(inp.rgb, vec3(0.299, 0.587, 0.114));
    vec3 guns = vec3(0.0, 1.0, 2.0) * spread;
    vec3 col = 0.5 + 0.5 * cos(6.2832 * (volt * bands + cphase + u_time * crate * 0.25 + guns));
    // Keep black black: the colorizer output is gated by the input level.
    col *= smoothstep(0.02, 0.12, volt);
    return vec4(mix(inp.rgb, col, amount), inp.a);
}
