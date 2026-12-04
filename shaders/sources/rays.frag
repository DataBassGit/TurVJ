// @name Rays
// @type source
// @scale 0.5
// @param count 2 32 12 Count
// @param spin -3 3 0.5 Rotation
// @param soft 0 1 0.4 Softness
// @param pulse 0 1 0.5 Hit
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Rotating sunburst rays with a centre glow that flashes on the beat. One atan and one sqrt
// per pixel, rendered at half size.
vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    float r = length(p);
    float a = atan(p.y, p.x + 0.0001) * 0.159155;
    float n = floor(count + 0.5);
    float q = a * n + u_time * spin;
    float tri = abs(fract(q) * 2.0 - 1.0);
    float e = 0.02 + 0.45 * soft;
    float ray = smoothstep(0.5 - e, 0.5 + e, tri);
    float f = 1.0 - fract(u_beat);
    float fade = 1.0 / (1.0 + r * 2.5);
    float glow = 0.15 / (r + 0.15);
    vec3 col = mix(vec3(1.0, 0.85, 0.35), vec3(1.0, 0.25, 0.1), clamp(r * 1.5, 0.0, 1.0));
    col = col * (ray * fade + glow * 0.5) * (1.0 + pulse * f * 0.8);
    return vec4(min(col, 1.0), 1.0);
}
