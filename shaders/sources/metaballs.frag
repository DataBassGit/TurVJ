// @name Metaballs
// @type source
// @scale 0.5
// @param ballr 0.05 0.4 0.17 Size
// @param speed 0 3 0.8 Speed
// @param thresh 0.4 2.5 1 Thresh
// @param glowk 0 1.5 0.6 Glow
// @param hue 0 1 0.85 Color
// @param pulse 0 1 0.5 Hit
// Four moving blobs summed as r^2/d^2 fields, thresholded with a rim line and an outer halo.
// Eight sin/cos per pixel (constant loop of 4), so half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5) * vec2(u_aspect, 1.0);
    float t = u_time * speed;
    float f = 1.0 - fract(u_beat);
    float rr = ballr * (1.0 + pulse * f * 0.35);
    float r2 = rr * rr;
    float fld = 0.0;
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 4; i++) {
        float fi = float(i);
        vec2 bc = vec2(sin(t * (0.61 + 0.17 * fi) + fi * 1.7) * 0.36 * u_aspect,
                       cos(t * (0.47 + 0.13 * fi) + fi * 2.9) * 0.3);
        vec2 q = p - bc;
        float w = r2 / (dot(q, q) + 0.0004);
        fld += w;
        acc += hsv2rgb(vec3(hue + fi * 0.09, 0.8, 1.0)) * w;
    }
    vec3 bcol = acc / fld;
    float inside = smoothstep(thresh, thresh + 0.25, fld);
    float rim = 1.0 - smoothstep(0.0, 0.15 * thresh, abs(fld - thresh));
    float h = min(fld / thresh, 1.0);
    float halo = glowk * h * h;
    vec3 col = bcol * (halo * 0.6 + inside * 0.6);
    col += mix(bcol, vec3(1.0), 0.6) * rim * 0.8;
    return vec4(min(col, vec3(1.0)), 1.0);
}
