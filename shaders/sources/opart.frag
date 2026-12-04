// @name Op-art
// @type source
// @scale 0.5
// @prepare
// @param pattern 0 2 0 Pattern (squares / waves / dots)
// @param density 2 40 12 Density
// @param speed -3 3 1 Speed
// @param warp 0 1 0.5 Distortion
// @param hue -1 1 0.58 Hue (negative = B/W)
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Three op-art patterns in two colours, or black and white when the hue is set below zero. 0: concentric squares that
// wobble and move outwards. 1: a field of horizontal lines whose phase is bent by a slow travelling wave (Riley style).
// 2: a rotating halftone dot grid whose dots pulse with the beat and are smaller towards the edge.
// One sin or one sqrt per pixel at half size, no texture reads. Angles, wave phase, dot radius and colours are per frame.

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

#ifdef TV_VERTEX

// k0 = cos, sin of the grid angle, wave phase, dot radius   k1 = colour A   k2 = colour B   k3.x = pattern
void prepare()
{
    float a = u_time * speed * 0.25;
    float pulse = 0.5 + 0.5 * cos(u_beat * 6.2831853);
    k0 = vec4(cos(a), sin(a), u_time * speed * 0.6, 0.28 + 0.2 * warp * pulse);
    float bw = 1.0 - step(0.0, hue);
    k1 = vec4(mix(hsv2rgb(vec3(hue, 0.85, 1.0)), vec3(1.0), bw), 1.0);
    k2 = vec4(mix(hsv2rgb(vec3(hue + 0.45, 0.9, 0.3)), vec3(0.0), bw), 1.0);
    k3 = vec4(floor(pattern + 0.5), 0.0, 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    float px = density / u_res.y;
    float m;
    if (k3.x < 0.5)
    {
        float qx = p.x + warp * 0.06 * sin(p.y * 7.0 + k0.z);
        float r = max(abs(qx), abs(p.y));
        float tri = abs(fract(r * density - k0.z * 0.5) - 0.5) * 2.0;
        m = clamp((tri - 0.5) / (2.0 * px) + 0.5, 0.0, 1.0);
    }
    else if (k3.x < 1.5)
    {
        float ph = p.y * density + warp * 3.0 * sin(p.x * 2.4 + k0.z * 0.7);
        float tri = abs(fract(ph) - 0.5) * 2.0;
        m = clamp((tri - 0.5) / (2.0 * px * (1.0 + 2.0 * warp)) + 0.5, 0.0, 1.0);
    }
    else
    {
        vec2 q = vec2(k0.x * p.x - k0.y * p.y, k0.y * p.x + k0.x * p.y) * density;
        float r = length(fract(q) - 0.5);
        float rad = k0.w * clamp(1.15 - 0.6 * dot(p, p), 0.3, 1.2);
        m = clamp((rad - r) / px + 0.5, 0.0, 1.0);
    }
    return vec4(mix(k2.rgb, k1.rgb, m), 1.0);
}

#endif
