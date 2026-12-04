// @name Edge scan
// @type effect
// @prepare
// @param width 0 1 0.3 Band width
// @param speed 0.1 4 1 Speed (sweeps per 4 beats)
// @param dirn 0 3 0 Dir (→/↑/↗/↖)
// @param dim 0 1 0.7 Darken outside band
// @param hue 0 1 0.55 Edge color
// @param keep 0 1 0.15 Keep original
// Only inside a band that sweeps across the picture (locked to the beat) the edges are lit in a neon colour and the picture is at
// full brightness; outside the band the picture is dimmed. Edges come from a brightness gradient with three reads (centre, right,
// up). Direction, band position and colour are worked out once per frame in prepare().
#ifdef TV_VERTEX

// k0 = direction xy, band centre, 1 / band half width     k1 = edge colour, dim     k2.xy = 1.5 px in uv
void prepare()
{
    float di = floor(dirn + 0.5);
    vec2 n = vec2(1.0, 0.0);
    n = di > 0.5 ? vec2(0.0, 1.0) : n;
    n = di > 1.5 ? vec2(0.70710678) : n;
    n = di > 2.5 ? vec2(-0.70710678, 0.70710678) : n;
    float ext = 0.5 * (abs(n.x) * u_aspect + abs(n.y));
    float w = 0.02 + 0.4 * width;
    float c = mix(-ext - w, ext + w, fract(u_beat * speed * 0.25));
    k0 = vec4(n, c, 1.0 / w);
    vec3 col = 0.5 + 0.5 * cos(6.2832 * (hue + vec3(0.0, 0.33, 0.67)));
    k1 = vec4(mix(col, vec3(1.0), 0.35), dim);
    k2 = vec4(1.5 / u_res.x, 1.5 / u_res.y, 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec3 wl = vec3(0.299, 0.587, 0.114);
    vec4 s = src(uv);
    float y0 = dot(s.rgb, wl);
    float y1 = dot(src(uv + vec2(k2.x, 0.0)).rgb, wl);
    float y2 = dot(src(uv + vec2(0.0, k2.y)).rgb, wl);
    float ed = clamp((abs(y0 - y1) + abs(y0 - y2)) * 6.0, 0.0, 1.0);

    float sp = dot((uv - 0.5) * vec2(u_aspect, 1.0), k0.xy);
    float band = clamp(1.0 - abs(sp - k0.z) * k0.w, 0.0, 1.0);

    vec3 col = s.rgb * (1.0 - k1.a * (1.0 - band)) + k1.rgb * (ed * band * 1.3);
    col = mix(col, s.rgb, keep);
    return vec4(min(col, vec3(1.0)), s.a);
}

#endif
