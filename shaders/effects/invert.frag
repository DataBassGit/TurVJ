// @name Negative
// @type effect
// @param amount 0 1 1 Degree
// Inverts the colours; `amount` fades between the original and the negative.
vec4 render(vec2 uv)
{
    vec4 c = src(uv);
    return vec4(mix(c.rgb, 1.0 - c.rgb, amount), c.a);
}
