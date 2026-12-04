// @name Defocus
// @type effect
// @param radius 0 8 2 Radius (px)
// @param amount 0 1 1 Degree
// 3x3 box blur whose tap spacing is `radius` pixels. Nine texture reads (the maximum
// allowed for an effect), constant 3x3 loop.
vec4 render(vec2 uv)
{
    vec2 o = vec2(radius) / u_res;
    vec4 sum = vec4(0.0);
    for (int i = -1; i <= 1; i++) {
        for (int j = -1; j <= 1; j++) {
            sum += src(uv + vec2(float(i), float(j)) * o);
        }
    }
    vec4 c = src(uv);
    vec4 b = sum / 9.0;
    return vec4(mix(c.rgb, b.rgb, amount), c.a);
}
