// @name Mapping: masks
// @type source
// @scale 0.5
// @prepare
// @param shape 0 5 0 Shape (circle/frame/triangle/hexagon/cross/stripes)
// @param size 0.1 1.2 0.6 Size
// @param bstep 0 1 0.5 Size jump per beat
// @param edge 0 0.15 0 Soft edge
// @param invert 0 1 0 Invert
// @param rotation 0 1 0 Tilt
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Geometric masks for the Multiply blend or a luma key: white inside the shape, black and transparent outside (the alpha is the
// mask itself, so the Alfa blend works too). Shapes: circle, rectangle frame, triangle, hexagon, cross, stripe grid. The size
// takes a hard step on every beat (four sizes in a row, bstep sets how far apart), edge softens the border, invert swaps inside and
// outside, rotation turns the shape by a whole turn over its range.
// The angle and the stepped size are worked out once per frame in prepare(). Per pixel one distance function and a smoothstep, no
// trigonometry and no texture reads; half size.

#ifdef TV_VERTEX

// k0 = cos, sin of the angle, size on this beat, shape number    k1 = soft edge, invert
void prepare()
{
    float a = rotation * 6.2831853;
    float sz = size * (1.0 + bstep * (0.25 * mod(floor(u_beat), 4.0) - 0.4));
    k0 = vec4(cos(a), sin(a), sz, floor(shape + 0.5));
    k1 = vec4(edge, step(0.5, invert), 0.0, 0.0);
}

#else

// Signed distance to the shape in picture heights: negative inside.
float shapeDist(vec2 q, float sz, float sh)
{
    float d = length(q) - sz * 0.5;
    if (sh > 4.5)
    {
        // Stripe grid: lines of a fifth of the cell width, cells a third of the size.
        float cell = sz * 0.34;
        vec2 g = abs(fract(q / cell + 0.5) - 0.5) * cell;
        d = min(g.x, g.y) - cell * 0.1;
    }
    else if (sh > 3.5)
    {
        // Cross: two bars.
        vec2 a = abs(q);
        d = min(max(a.x - sz * 0.5, a.y - sz * 0.15), max(a.x - sz * 0.15, a.y - sz * 0.5));
    }
    else if (sh > 2.5)
    {
        // Hexagon with flat top and bottom.
        vec2 a = abs(q);
        d = max(a.y, 0.8660254 * a.x + 0.5 * a.y) - sz * 0.45;
    }
    else if (sh > 1.5)
    {
        // Equilateral triangle, point up, centred on its centroid.
        d = max(-q.y, 0.8660254 * abs(q.x) + 0.5 * q.y) - sz * 0.3;
    }
    else if (sh > 0.5)
    {
        // Rectangle frame: a band about an eighth of the size thick.
        vec2 a = abs(q) - vec2(sz * 0.7, sz * 0.5);
        float th = sz * 0.06;
        d = abs(max(a.x, a.y) + th) - th;
    }
    return d;
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    vec2 q = vec2(k0.x * p.x + k0.y * p.y, k0.x * p.y - k0.y * p.x);
    float d = shapeDist(q, k0.z, k0.w);
    float h = max(k1.x, 1.0 / u_res.y);
    float m = 1.0 - smoothstep(-h, h, d);
    m = mix(m, 1.0 - m, k1.y);
    return vec4(vec3(m), m);
}

#endif
