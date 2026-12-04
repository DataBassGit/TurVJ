// @name Heat haze
// @type effect
// @prepare
// @param strength 0 1 0.4 Amount
// @param cells 2 60 14 Fineness (cells high)
// @param speed 0 3 1 Speed
// @param bias 0 1 0.6 More below
// Heat haze: the picture is displaced by one smooth noise() read that scrolls upwards, so it shimmers like air over hot asphalt.
// With bias the effect is strongest at the bottom and fades towards the top. Scroll offsets come from prepare().
// Two texture reads per pixel (one noise, one picture).
#ifdef TV_VERTEX

// k0.x = noise coordinate scale, k0.yz = scroll offsets (the noise tile repeats with period 1)
void prepare()
{
    float k = cells / 256.0;
    k0 = vec4(k, fract(u_time * speed * 0.4 * k), fract(u_time * speed * 0.1 * k), 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 p = vec2(uv.x * u_aspect, uv.y) * k0.x - vec2(k0.z, k0.y);
    vec2 n = noise(p).rg - 0.5;
    float w = 1.0 - bias * uv.y;
    return src(uv + n * (0.05 * strength * w));
}

#endif
