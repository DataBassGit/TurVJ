// @name Moire
// @type source
// @scale 0.5
// @param freq 4 60 24 Density
// @param speed 0 3 1 Speed
// @param offs 0 1 0.4 Center spacing
// @param thirdk 0 1 0.4 Third layer
// @param hue 0 1 0.6 Color
// @param pulse 0 1 0.5 Hit
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Two concentric ring patterns with drifting centres plus an optional rotating line pattern, combined with XOR
// to make moire interference. Motion uses a cheap smooth wave instead of sin, so no trigonometry at full size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Smooth wave in -1..1 with period 1 (a sine look-alike without trig).
float sw(float x)
{
    float tr = abs(fract(x) * 2.0 - 1.0);
    return (tr * tr * (3.0 - 2.0 * tr)) * 2.0 - 1.0;
}

// Anti-aliased black/white band, period 1 in x.
float band(float x)
{
    float tr = abs(fract(x) * 2.0 - 1.0);
    float w = clamp(fwidth(x) * 1.5, 0.02, 0.5);
    return smoothstep(0.5 - w, 0.5 + w, tr);
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    float t = u_time * speed * 0.3;
    float f = 1.0 - fract(u_beat);
    float frq = freq * (1.0 + pulse * f * 0.06);
    vec2 c1 = offs * 0.5 * vec2(sw(t * 0.37), sw(t * 0.29 + 0.25));
    vec2 c2 = offs * 0.5 * vec2(sw(t * 0.23 + 0.5), sw(t * 0.41 + 0.75));
    float a = band(length(p - c1) * frq - t * 0.8);
    float b = band(length(p - c2) * frq * 1.03 + t * 0.6);
    vec2 ld = normalize(vec2(sw(t * 0.1 + 0.25), sw(t * 0.1)));
    float l = band(dot(p, ld) * frq * 0.5 + t * 0.3);
    float ab = abs(a - b);
    float res = abs(ab - thirdk * l);
    vec3 col = mix(vec3(0.02), hsv2rgb(vec3(hue, 0.45, 1.0)), res);
    return vec4(col, 1.0);
}
