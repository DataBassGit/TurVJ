// @name Stars
// @type source
// @scale 0.5
// @param speed 0 3 0.5 Speed
// @param density 0 1 0.5 Density
// @param bigness 0 1 0.5 Size
// @param hue 0 1 0.6 Hue
// Three parallax layers of cell-grid stars; each cell reads one noise() texel for its star.
// Three texture reads and no trig, rendered at half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

float starLayer(vec2 p, float cellsz, float drift, float seed)
{
    vec2 q = p * cellsz + vec2(u_time * speed * drift, seed * 3.7);
    vec2 cell = floor(q) + vec2(seed * 41.0, seed * 17.0);
    vec2 f = fract(q);
    vec4 r = noise((cell + 0.5) / 256.0);
    vec2 pos = 0.2 + 0.6 * r.gb;
    float rad = (0.03 + 0.1 * bigness) * (0.5 + r.a);
    float s = 1.0 - smoothstep(0.0, rad, length(f - pos));
    float tw = 0.65 + 0.35 * abs(fract(r.a * 7.0 + u_time * (0.3 + r.b)) * 2.0 - 1.0);
    return s * s * step(1.0 - density * 0.5, r.r) * tw * (0.4 + 0.6 * r.a);
}

vec4 render(vec2 uv)
{
    vec2 p = uv * vec2(u_aspect, 1.0);
    float sum = starLayer(p, 8.0, 0.15, 0.0) + 0.8 * starLayer(p, 14.0, 0.3, 1.0) +
                0.6 * starLayer(p, 24.0, 0.6, 2.0);
    vec3 tint = mix(vec3(1.0), hsv2rgb(vec3(hue, 1.0, 1.0)), 0.5);
    return vec4(vec3(0.0, 0.01, 0.03) + tint * min(sum, 1.0), 1.0);
}
