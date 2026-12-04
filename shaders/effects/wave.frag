// @name Waves
// @type effect
// @param amount 0 0.1 0.02 Amount
// @param freq 1 20 4 Frequency
// @param speed -2 2 0.5 Speed
// @param vert 0 1 0 Vertical wave
// Animated sine ripple displacement (horizontal, optionally vertical too). One texture
// read; the sines are polynomial approximations.
float sinT(float t)
{
    float x = fract(t + 0.5) * 2.0 - 1.0;
    float s = 4.0 * x * (1.0 - abs(x));
    return 0.225 * (s * abs(s) - s) + s;
}

vec4 render(vec2 uv)
{
    float t = u_time * speed;
    float dx = sinT(uv.y * freq + t) * amount;
    float dy = sinT(uv.x * u_aspect * freq + t * 0.8) * amount * vert;
    return src(uv + vec2(dx, dy));
}
