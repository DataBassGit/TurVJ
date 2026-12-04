// @name Glitch
// @type effect
// @param amount 0 1 0.5 Amount
// @param bands 4 60 16 Stripe count
// @param rate 0.5 20 6 Change speed
// @param split 0 1 0.5 RGB split
// Horizontal band displacement picked per band and time slot from one noise() texel, with an
// RGB split inside hit bands. One noise read plus three picture reads.
vec4 render(vec2 uv)
{
    float row = floor(uv.y * bands);
    float slot = floor(u_time * rate);
    vec4 n = noise((vec2(row, slot * 7.0) + 0.5) / 256.0);
    float hit = step(1.0 - amount * 0.6, n.r);
    float off = (n.g - 0.5) * 0.4 * amount * hit;
    float sp = split * 0.03 * amount * hit * (0.5 + n.b);
    vec4 g = src(vec2(uv.x + off, uv.y));
    float rr = src(vec2(uv.x + off + sp, uv.y)).r;
    float bb = src(vec2(uv.x + off - sp, uv.y)).b;
    return vec4(rr, g.g, bb, g.a);
}
