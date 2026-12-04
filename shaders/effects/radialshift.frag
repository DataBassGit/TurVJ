// @name Radial aberration
// @type effect
// @prepare
// @param amount 0 1 0.5 Amount
// @param pulse 0 1 0.5 Hit on beats
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Chromatic aberration that grows towards the edges: red is sampled slightly further out from the centre, blue slightly further
// in, green stays. The beat widens it for a moment (pulse). Three texture reads, the shift per frame comes from prepare().
#ifdef TV_VERTEX

void prepare()
{
    float f = 1.0 - fract(u_beat);
    k0 = vec4(amount * 0.05 * (1.0 + pulse * f * f * 2.0), 0.0, 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 c = vec2(0.5 + ctrx, 0.5 + ctry);
    vec2 d = uv - c;
    vec4 g = src(uv);
    float r = src(c + d * (1.0 + k0.x)).r;
    float b = src(c + d * (1.0 - k0.x)).b;
    return vec4(r, g.g, b, g.a);
}

#endif
