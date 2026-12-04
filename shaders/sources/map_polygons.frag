// @name Mapping: polygons
// @type source
// @scale 0.5
// @prepare
// @param sides 3 8 6 Side count
// @param rings 2 16 6 Ring density
// @param speed -3 3 1 Speed (negative = inward)
// @param rotation -2 2 0.3 Rotation
// @param hue 0 1 0.55 Hue
// @param hstep -0.3 0.3 0.08 Hue shift
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Concentric regular polygons with 3 to 8 sides, drawn without atan: the distance of a pixel from the centre is the largest
// dot product with the outward side normals (eight of them, repeated when the polygon has fewer sides), which prepare()
// rotates once per frame. Rings alternate dark and bright flat colours, each ring shifts the hue by a step, and the
// rings grow outward (or inward with a negative speed) and also jump forward on every beat. Eight dot products, no texture
// reads, no trigonometry per pixel; half size.

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

#ifdef TV_VERTEX

vec2 nrm(float k, float n, float a)
{
    float ang = a + mod(k, n) * (6.2831853 / n);
    return vec2(cos(ang), sin(ang));
}

// k0..k3 = the eight side normals   k4.x = ring phase
void prepare()
{
    float n = clamp(floor(sides + 0.5), 3.0, 8.0);
    float a = u_time * rotation * 0.4;
    k0 = vec4(nrm(0.0, n, a), nrm(1.0, n, a));
    k1 = vec4(nrm(2.0, n, a), nrm(3.0, n, a));
    k2 = vec4(nrm(4.0, n, a), nrm(5.0, n, a));
    k3 = vec4(nrm(6.0, n, a), nrm(7.0, n, a));
    float dir = 2.0 * step(0.0, speed) - 1.0;
    float push = 0.5 * dir * (floor(u_beat) + smoothstep(0.0, 0.25, fract(u_beat)));
    k4 = vec4(u_time * speed * 0.4 + push, 0.0, 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    float d = max(max(max(dot(p, k0.xy), dot(p, k0.zw)), max(dot(p, k1.xy), dot(p, k1.zw))),
                  max(max(dot(p, k2.xy), dot(p, k2.zw)), max(dot(p, k3.xy), dot(p, k3.zw))));
    float zr = d * rings - k4.x;
    float ri = floor(zr);
    float par = step(0.5, fract(ri * 0.5));
    vec3 col = hsv2rgb(vec3(hue + ri * hstep, 0.85 - 0.2 * par, 0.3 + 0.7 * par));

    float f = 1.0 - fract(u_beat);
    float ln = step(fract(zr), 0.06);
    col = mix(col, vec3(1.0), ln * (0.25 + 0.4 * f * f));
    return vec4(col, 1.0);
}

#endif
