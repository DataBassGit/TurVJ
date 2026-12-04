// @name Hexagons
// @type source
// @scale 0.5
// @param cells 3 24 9 Cell count
// @param speed 0 4 1 Speed
// @param fillk 0.05 1 0.3 Lighting
// @param edgew 0.01 0.2 0.04 Edges
// @param hue 0 1 0.55 Color
// @param pulse 0 1 0.6 Hit
// Hexagonal honeycomb whose cells light up and fade at random (one noise read per cell) and flash on the beat.
// Pure arithmetic plus a single texture read per pixel, no trigonometry, so full size is affordable.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5) * vec2(u_aspect, 1.0) * cells;
    vec2 rr = vec2(1.0, 1.7320508);
    vec2 hh = rr * 0.5;
    vec2 ga = mod(p, rr) - hh;
    vec2 gb = mod(p - hh, rr) - hh;
    vec2 gv = dot(ga, ga) < dot(gb, gb) ? ga : gb;
    vec2 ctr = p - gv;
    vec2 ci = vec2(floor(ctr.x * 2.0 + 0.5), floor(ctr.y * 1.1547005 + 0.5));
    vec4 n = noise((ci + 0.5) / 256.0);

    float d = max(dot(abs(gv), vec2(0.5, 0.8660254)), abs(gv.x));
    float f = 1.0 - fract(u_beat);
    float ph = fract(n.x + u_time * speed * 0.2);
    float glow = clamp(1.0 - ph / fillk, 0.0, 1.0);
    glow = glow * glow;
    float kick = pulse * f * f * step(0.6, n.y);
    float lum = glow + kick;

    float inner = 0.5 - edgew * 2.0;
    float body = 1.0 - smoothstep(inner - 0.06, inner, d);
    float edge = smoothstep(0.5 - edgew - 0.03, 0.5 - edgew, d);

    vec3 hcol = hsv2rgb(vec3(hue + n.z * 0.2, 0.75, 1.0));
    vec3 ecol = hsv2rgb(vec3(hue + 0.1, 0.5, 1.0));
    vec3 col = hcol * (0.06 + 1.1 * lum) * body;
    col += ecol * edge * (0.25 + 0.5 * lum + 0.6 * pulse * f);
    return vec4(min(col, vec3(1.0)), 1.0);
}
