// @name Mapping: square tunnel
// @type source
// @scale 0.5
// @prepare
// @param sides 0 2 0 Shape (square/hexagon/triangle)
// @param speed -3 3 1 Speed
// @param rings 0.5 4 1.5 Ring density
// @param panels 1 12 4 Panels
// @param rotation -2 2 0.3 Rotation
// @param hue 0 1 0.55 Hue
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Square, hexagonal or triangular tunnel without atan: the depth is 1 / (max-norm of the point against the side normals), rings are
// floor(depth - time), the panels along a side come from the point's coordinate along that side. Flat alternating colours, and the
// tunnel also steps forward on every beat. Normals, colours and phase are worked out once per frame in prepare().
// Per pixel: three dot products, one division, no trigonometry and no texture reads; half size. The checker edges are
// smoothed in the shader itself (fwidth), which is what keeps the half-size picture from breaking into stairs.

#ifdef TV_VERTEX

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// k0 = normals 0 and 1 (xy, zw)    k1 = normal 2 (xy), 1 = take abs of the dots (square, hexagon), 1 / half side length
// k2 = colour A   k3 = colour B    k4 = ring phase
void prepare()
{
    float m = floor(sides + 0.5);
    float hex = step(0.5, m) * step(m, 1.5);
    float tri = step(1.5, m);
    float sq = 1.0 - hex - tri;

    float a = mod(u_time * rotation * 0.5, 6.2831853);
    float c = cos(a);
    float s = sin(a);
    vec2 n0 = vec2(c, s);
    vec2 n60 = vec2(0.5 * c - 0.8660254 * s, 0.5 * s + 0.8660254 * c);
    vec2 n90 = vec2(-s, c);
    vec2 n120 = vec2(-0.5 * c - 0.8660254 * s, -0.5 * s + 0.8660254 * c);
    vec2 n240 = vec2(-0.5 * c + 0.8660254 * s, -0.5 * s - 0.8660254 * c);
    vec2 n1 = n90 * sq + n60 * hex + n120 * tri;
    vec2 n2 = n0 * sq + n120 * hex + n240 * tri;

    float bt = fract(u_beat);
    float push = 0.5 * (floor(u_beat) + smoothstep(0.0, 0.25, bt));
    k0 = vec4(n0, n1);
    k1 = vec4(n2, 1.0 - tri, sq + 1.7320508 * hex + 0.57735027 * tri);
    k2 = vec4(hsv2rgb(vec3(hue, 0.9, 1.0)), 1.0);
    k3 = vec4(hsv2rgb(vec3(hue + 0.55, 0.85, 0.22)), 1.0);
    k4 = vec4(u_time * speed * 0.4 + push, 0.0, 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    float d0 = dot(p, k0.xy);
    float d1 = dot(p, k0.zw);
    float d2 = dot(p, k1.xy);
    float s0 = mix(d0, abs(d0), k1.z);
    float s1 = mix(d1, abs(d1), k1.z);
    float s2 = mix(d2, abs(d2), k1.z);
    float rr = max(max(s0, max(s1, s2)), 0.015);

    // Which side is nearest in max-norm: its normal gives the tangent, the sign tells the two halves apart.
    float c1 = step(s0, s1);
    float c2 = step(max(s0, s1), s2);
    float sid = mix(c1, 2.0, c2);
    float dsel = mix(mix(d0, d1, c1), d2, c2);
    vec2 tn = mix(mix(k0.xy, k0.zw, c1), k1.xy, c2);
    float us = dot(p, vec2(-tn.y, tn.x));

    float zr = 0.3 / rr * rings - k4.x;
    float pu = (us / rr * k1.w * 0.5 + 0.5) * floor(panels + 0.5);
    // Checkerboard of rings and panels with edges one pixel soft: each is a square wave made from a triangle wave
    // divided by how fast it changes across a pixel, and the two are combined as exclusive-or.
    float wz = min(fwidth(zr), 0.5);
    float wp = min(fwidth(pu), 0.5);
    float qz = clamp((abs(fract(zr * 0.5) * 2.0 - 1.0) - 0.5) / wz + 0.5, 0.0, 1.0);
    float qp = clamp((abs(fract(pu * 0.5) * 2.0 - 1.0) - 0.5) / wp + 0.5, 0.0, 1.0);
    float par = qz + qp - 2.0 * qz * qp;

    float tint = mod(sid + step(dsel, 0.0), 2.0);
    vec3 col = mix(k3.rgb, k2.rgb, par) * (1.0 - 0.2 * tint);

    // A light line on every ring boundary, brighter on the beat.
    float f = 1.0 - fract(u_beat);
    float ln = clamp((0.07 - fract(zr)) / wz + 0.5, 0.0, 1.0);
    col = mix(col, vec3(1.0), ln * (0.3 + 0.5 * f * f));

    // Darker toward the vanishing point, where the rings become too thin to draw.
    col *= smoothstep(0.03, 0.22, rr);
    return vec4(col, 1.0);
}

#endif
