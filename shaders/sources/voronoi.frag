// @name Voronoi
// @type source
// @scale 0.5
// @param cellsn 2 14 6 Cell count
// @param speed 0 3 0.6 Speed
// @param chaos 0 1 0.7 Chaos
// @param edgew 0.02 0.4 0.12 Edge width
// @param hue 0 1 0.6 Color
// @param pulse 0 1 0.5 Hit
// Cheap cellular pattern: only the 2x2 jittered cells around the nearest grid corner are checked (4 noise reads),
// so it is an approximation of Voronoi, with glowing cell edges. Half size because of the four lookups.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec2 tri2(vec2 x)
{
    return abs(fract(x) * 2.0 - 1.0);
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5) * vec2(u_aspect, 1.0) * cellsn;
    vec2 base = floor(p - 0.5);
    float t = u_time * speed * 0.15;
    float jt = chaos * 0.9;
    float d1 = 9.0;
    float d2 = 9.0;
    float idh = 0.0;
    for (int i = 0; i < 4; i++) {
        float fi = float(i);
        vec2 off = vec2(fi - 2.0 * floor(fi * 0.5), floor(fi * 0.5));
        vec2 cc = base + off;
        vec4 n = noise((cc + 0.5) / 256.0);
        vec2 pt = cc + 0.5 + jt * (tri2(n.xy + t * (0.5 + n.zw)) - 0.5);
        vec2 q = p - pt;
        float dd = dot(q, q);
        if (dd < d1) {
            d2 = d1;
            d1 = dd;
            idh = n.z;
        } else {
            d2 = min(d2, dd);
        }
    }
    float s1 = sqrt(d1);
    float e = sqrt(d2) - s1;
    float f = 1.0 - fract(u_beat);
    float ew = edgew * (1.0 + pulse * f * 2.0);
    float edge = 1.0 - smoothstep(0.0, ew, e);
    float fillv = 0.15 + 0.55 * (1.0 - clamp(s1 * 1.4, 0.0, 1.0));
    vec3 col = hsv2rgb(vec3(hue + idh * 0.35, 0.8, fillv));
    col += hsv2rgb(vec3(hue + 0.08, 0.35, 1.0)) * edge * (0.8 + pulse * f);
    return vec4(min(col, vec3(1.0)), 1.0);
}
