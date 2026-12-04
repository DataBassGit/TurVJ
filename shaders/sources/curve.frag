// @name Curve
// @type source
// @scale 0.5
// @param lobes 1 12 5 Lobes
// @param speed -3 3 1 Speed
// @param glowsize 0 1 0.4 Glow
// @param hue 0 1 0.55 Color
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Two glowing rose curves (r = base + amp*cos(n*angle)) using a gradient-corrected distance
// estimate instead of marching. Five trig calls per pixel, so half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

float glowCurve(float ang, float rad, float kk, float ph, float base, float amp, float wd)
{
    float arg = kk * ang + ph;
    float f = base + amp * cos(arg);
    float s = amp * kk * sin(arg) / rad;
    float d = abs(rad - f) / sqrt(1.0 + s * s);
    float g = wd / (d + wd);
    return g * g;
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0) * 2.0;
    float r = max(length(p), 0.05);
    float a = atan(p.y, p.x + 0.0001);
    float n = floor(lobes + 0.5);
    float t = u_time * speed;
    float pump = 0.08 * (1.0 - fract(u_beat));
    float wd = 0.004 + 0.03 * glowsize;
    float g1 = glowCurve(a, r, n, t, 0.55, 0.25 + pump, wd);
    float g2 = glowCurve(a, r, n + 1.0, -t * 0.8, 0.55, 0.15, wd);
    vec3 c1 = hsv2rgb(vec3(hue, 0.85, 1.0));
    vec3 c2 = hsv2rgb(vec3(hue + 0.33, 0.85, 1.0));
    return vec4(min(c1 * g1 + c2 * g2, 1.0), 1.0);
}
