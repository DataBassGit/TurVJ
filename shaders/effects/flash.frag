// @name Flash per beat
// @type effect
// @param amount 0 1 0.7 Degree
// @param duty 0.02 1 0.2 Flash length
// @param rate 0.25 4 1 Bar division
// @param tone 0 1 0 White / black
// Beat-locked flash: tone 0 flashes to white, tone 1 blacks out except during the flash window.
// One texture read, no trig.
vec4 render(vec2 uv)
{
    vec4 c = src(uv);
    float on = 1.0 - step(duty, fract(u_beat * rate));
    vec3 w = mix(c.rgb, vec3(1.0), amount * on);
    vec3 b = mix(c.rgb, vec3(0.0), amount * (1.0 - on));
    return vec4(mix(w, b, tone), c.a);
}
