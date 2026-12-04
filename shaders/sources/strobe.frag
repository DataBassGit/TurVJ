// @name Strobe
// @type source
// @scale 0.125
// @param rate 0.25 4 1 Bar division
// @param duty 0.02 0.95 0.3 Flash length
// @param hue 0 1 0 Hue
// @param sat 0 1 0 Sat
// Full-frame colour flash locked to the beat: on while fract(u_beat * rate) < duty.
// No reads and no trig, so it is rendered at the smallest size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    float on = 1.0 - step(duty, fract(u_beat * rate));
    return vec4(hsv2rgb(vec3(hue, sat, 1.0)) * on, 1.0);
}
