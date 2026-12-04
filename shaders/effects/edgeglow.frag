// @name Glowing edges
// @type effect
// @param strength 0 8 3 Amount
// @param edgew 0.5 3 1 Width (px)
// @param hue 0 1 0.5 Edge color
// @param amount 0 1 0.8 Degree
// Detects edges from four neighbours and adds them back as a coloured glow over a slightly
// darkened picture. Five texture reads, light arithmetic.
float luma(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 o = vec2(edgew) / u_res;
    vec4 c = src(uv);
    float gx = luma(src(uv + vec2(o.x, 0.0)).rgb) - luma(src(uv - vec2(o.x, 0.0)).rgb);
    float gy = luma(src(uv + vec2(0.0, o.y)).rgb) - luma(src(uv - vec2(0.0, o.y)).rgb);
    float e = clamp(length(vec2(gx, gy)) * strength, 0.0, 1.0);
    vec3 col = c.rgb * (1.0 - 0.4 * amount) + hsv2rgb(vec3(hue, 0.8, 1.0)) * e * amount;
    return vec4(min(col, 1.0), c.a);
}
