// @name Mapping: cubes
// @type source
// @scale 0.5
// @prepare
// @param size 0.1 0.5 0.28 Size
// @param spdx -2 2 0.4 Rotation X
// @param spdy -2 2 0.6 Rotation Y
// @param hue 0 1 0.58 Hue
// @param edge 0.01 0.25 0.06 Edge width
// @param fill 0 1 1 Fill (0 = wire)
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// One cube by an analytic ray-box (slab) test with mild perspective. The rotation matrix is built once per frame in prepare().
// Every face has its own flat colour (the face is the slab the ray enters through); edges light up where the entry point is close
// to a second slab, and the back edges show through a little, so with fill 0 it reads as a wireframe. Transparent around the cube.
// No texture reads, one vector division and about 60 arithmetic operations per pixel; half size.

#ifdef TV_VERTEX

// k0..k2 = rows of the rotation matrix (xyz), k3 = 1 / half size of the cube (scaled by the beat), camera distance
void prepare()
{
    float ax = mod(0.6 + u_time * spdx, 6.2831853);
    float ay = mod(0.7 + u_time * spdy, 6.2831853);
    float cx = cos(ax);
    float sx = sin(ax);
    float cy = cos(ay);
    float sy = sin(ay);
    float f = 1.0 - fract(u_beat);
    k0 = vec4(cy, 0.0, sy, 0.0);
    k1 = vec4(sx * sy, cx, -sx * cy, 0.0);
    k2 = vec4(-cx * sy, sx, cx * cy, 0.0);
    k3 = vec4(1.0 / (size * (1.0 + 0.05 * f * f)), 4.0, 0.0, 0.0);
}

#else

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// How close a point on the cube surface (coordinates -1..1) is to an edge: 1 on the edge, 0 away from it.
float edgeAt(vec3 h)
{
    vec3 a = abs(h);
    float med = max(min(a.x, a.y), min(max(a.x, a.y), a.z));
    return smoothstep(1.0 - edge - 0.02, 1.0 - edge, med);
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    // Camera on the z axis at distance k3.y; the plane z = 0 is mapped 1:1 to the picture.
    vec3 ro = vec3(0.0, 0.0, -k3.y);
    vec3 rd = vec3(p, k3.y);
    vec3 o = vec3(dot(k0.xyz, ro), dot(k1.xyz, ro), dot(k2.xyz, ro)) * k3.x;
    vec3 d = vec3(dot(k0.xyz, rd), dot(k1.xyz, rd), dot(k2.xyz, rd)) * k3.x;

    vec3 inv = mix(vec3(-1.0), vec3(1.0), step(0.0, d)) / max(abs(d), vec3(0.00001));
    vec3 t1 = (-1.0 - o) * inv;
    vec3 t2 = (1.0 - o) * inv;
    vec3 tn = min(t1, t2);
    vec3 tf = max(t1, t2);
    float tin = max(tn.x, max(tn.y, tn.z));
    float tout = min(tf.x, min(tf.y, tf.z));
    float hit = step(tin, tout) * step(0.0, tout);
    if (hit < 0.5)
    {
        return vec4(0.0);
    }

    // Entry face: the slab with the largest entry distance.
    vec3 h = o + tin * d;
    float fx = step(tn.y, tn.x) * step(tn.z, tn.x);
    float fy = (1.0 - fx) * step(tn.z, tn.y);
    float fz = 1.0 - fx - fy;
    float pos = step(0.0, dot(h, vec3(fx, fy, fz)));
    float fid = fy * 2.0 + fz * 4.0 + pos;
    float f = 1.0 - fract(u_beat);
    vec3 face = hsv2rgb(vec3(hue + 0.09 * fid, 0.88, 0.62 + 0.38 * pos)) * (0.93 + 0.07 * f * f);

    float eF = edgeAt(h);
    float eB = edgeAt(o + tout * d);
    vec3 ecol = hsv2rgb(vec3(hue, 0.25, 1.0));
    vec3 col = face * fill;
    col = mix(col, ecol, eF);
    col = mix(col, ecol * 0.6, eB * (1.0 - eF) * (1.0 - fill));
    float alpha = max(fill, max(eF, eB * 0.8));
    return vec4(col, alpha);
}

#endif
