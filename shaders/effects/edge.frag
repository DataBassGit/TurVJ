// @name Edges
// @type effect
// @param strength 0 8 3 Amount
// @param edgew 0.5 3 1 Width (px)
// @param amount 0 1 1 Degree
// @param inv 0 1 0 Inversion
// Sobel-lite edge detector: luma differences from four neighbours. Five texture reads
// (centre kept for alpha and the blend), light arithmetic.
float luma(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

vec4 render(vec2 uv)
{
    vec2 o = vec2(edgew) / u_res;
    vec4 c = src(uv);
    float gx = luma(src(uv + vec2(o.x, 0.0)).rgb) - luma(src(uv - vec2(o.x, 0.0)).rgb);
    float gy = luma(src(uv + vec2(0.0, o.y)).rgb) - luma(src(uv - vec2(0.0, o.y)).rgb);
    float e = clamp(length(vec2(gx, gy)) * strength, 0.0, 1.0);
    e = mix(e, 1.0 - e, inv);
    return vec4(mix(c.rgb, vec3(e), amount), c.a);
}
