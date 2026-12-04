// @name Retro grid
// @type source
// @scale 0.5
// @param speed 0 4 1 Speed
// @param curvk -1 1 0.4 Curvature
// @param gridn 2 16 6 Grid density
// @param glowk 0 1.5 0.8 Glow
// @param hue 0 1 0.85 Color
// @param pulse 0 1 0.5 Hit
// Synthwave floor: a perspective grid scrolling towards the viewer, a striped sun and a glow at the horizon.
// No trigonometry or texture reads, only arithmetic and fwidth for anti-aliasing; half size to keep it light.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    float hz = 0.46;
    float xc = (uv.x - 0.5) * u_aspect;
    float f = 1.0 - fract(u_beat);
    float dy = hz - uv.y - curvk * 0.3 * xc * xc;
    vec3 col = vec3(0.0);
    // Derivatives are taken outside the branch so every pixel of a 2x2 quad has them.
    float depth = 0.25 / max(dy, 0.004);
    vec2 g = vec2(xc * depth, depth) * (gridn * 0.7);
    g.y += u_time * speed;
    vec2 fw = fwidth(g);
    if (dy > 0.0) {
        vec2 dl = abs(fract(g + 0.5) - 0.5);
        vec2 li = 1.0 - smoothstep(vec2(0.0), vec2(0.03) + fw * 1.2, dl);
        float fade = smoothstep(0.0, 0.1, dy);
        float l = max(li.x, li.y) * fade;
        float bright = 0.7 + pulse * f * 1.2;
        col = hsv2rgb(vec3(hue + 0.75, 0.9, 0.1));
        col += hsv2rgb(vec3(hue, 0.75, 1.0)) * l * bright;
    } else {
        col = hsv2rgb(vec3(hue + 0.12, 0.85, 0.14));
        float sd = length(vec2(xc, uv.y - (hz + 0.17)));
        float sunmask = 1.0 - smoothstep(0.15, 0.16, sd);
        float cut = mix(1.0, step(0.5, fract(uv.y * 28.0)), smoothstep(hz + 0.17, hz, uv.y));
        vec3 suncol = hsv2rgb(vec3(hue + 0.15 - (uv.y - hz) * 0.4, 0.75, 1.0));
        col += suncol * sunmask * cut * clamp(glowk, 0.0, 1.0);
    }
    float haze = glowk * 0.06 / (abs(dy) + 0.06) * (1.0 + 0.5 * pulse * f);
    col += hsv2rgb(vec3(hue + 0.1, 0.7, 1.0)) * haze * 0.6;
    return vec4(min(col, vec3(1.0)), 1.0);
}
