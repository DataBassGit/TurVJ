// @name Shape mosaic
// @type effect
// @prepare
// @param size 8 120 40 Size (px)
// @param mode 0 2 1 Shape (triangles/hexagons/diamonds)
// @param outline 0 1 0.4 Outline
// @param levels 2 16 8 Color levels
// Mosaic of triangles, hexagons or diamonds: every cell is filled with the flat colour of the picture read at its centre (one read),
// quantised to the chosen number of levels per channel, with an optional dark outline drawn from the distance to the cell edge.
// The triangles alternate their diagonal, the hexagons come from two offset rectangular grids. Reciprocals come from prepare().
#ifdef TV_VERTEX

// k0.x = 1 / size, k0.y = levels - 1, k0.z = 1 / (levels - 1), k0.w = size     k1.xy = size / resolution
void prepare()
{
    float lv = floor(levels + 0.5) - 1.0;
    k0 = vec4(1.0 / size, lv, 1.0 / lv, size);
    k1 = vec4(size / u_res.x, size / u_res.y, 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 p = uv * u_res * k0.x;
    float md = floor(mode + 0.5);
    vec2 pc;
    float d;
    if (md < 0.5)
    {
        vec2 cl = floor(p);
        vec2 f = p - cl;
        float par = fract((cl.x + cl.y) * 0.5) * 2.0;
        f.x = mix(f.x, 1.0 - f.x, par);
        float up = step(1.0, f.x + f.y);
        float cy = mix(0.3333, 0.6667, up);
        float cx = mix(0.3333, 0.6667, up);
        cx = mix(cx, 1.0 - cx, par);
        pc = cl + vec2(cx, cy);
        float dl = min(min(f.x, f.y), (1.0 - f.x - f.y) * 0.7071);
        float du = min(min(1.0 - f.x, 1.0 - f.y), (f.x + f.y - 1.0) * 0.7071);
        d = mix(dl, du, up);
    }
    else if (md < 1.5)
    {
        vec2 r = vec2(1.0, 1.7320508);
        vec2 h = vec2(0.5, 0.8660254);
        vec2 a = p - r * floor(p * vec2(1.0, 0.57735027)) - h;
        vec2 ph = p - h;
        vec2 b = ph - r * floor(ph * vec2(1.0, 0.57735027)) - h;
        vec2 g = dot(a, a) < dot(b, b) ? a : b;
        pc = p - g;
        d = 0.5 - max(abs(g.x), dot(abs(g), h));
    }
    else
    {
        vec2 q = vec2(p.x + p.y, p.x - p.y) * 0.70710678;
        vec2 cl = floor(q);
        vec2 f = q - cl - 0.5;
        vec2 cc = cl + 0.5;
        pc = vec2(cc.x + cc.y, cc.x - cc.y) * 0.70710678;
        d = 0.5 - max(abs(f.x), abs(f.y));
    }
    vec4 s = src(pc * k1.xy);
    vec3 col = floor(s.rgb * k0.y + 0.5) * k0.z;
    float line = clamp((outline * 0.12 - d) * k0.w + 0.5, 0.0, 1.0) * clamp(outline * 8.0, 0.0, 1.0);
    col = mix(col, vec3(0.04, 0.03, 0.06), line);
    return vec4(col, s.a);
}

#endif
