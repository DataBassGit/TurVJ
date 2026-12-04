// @name Mapping: triangles
// @type source
// @scale 0.5
// @param size 3 30 10 Size
// @param hue 0 1 0.6 Palette hue
// @param spread 0 1 0.35 Hue spread
// @param flip 0 4 0.5 Flip per beat
// @param ripple 0 1 0.5 Wave from center
// @param outline 0 0.15 0.03 Outline
// Triangular tessellation: a skewed lattice, up or down triangle by the sum of the fractional parts. Each triangle is one
// flat colour from a four-step palette (one noise read); on the beat the palette index of a random share of the triangles
// moves on (ripple 0), or it moves on as a ring that spreads from the centre (ripple 1).
// One noise read and plain arithmetic per pixel, no trigonometry; half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5) * vec2(u_aspect, 1.0) * size;
    // Skewed lattice coordinates: p = x * (1, 0) + y * (0.5, 0.866).
    float yy = p.y * 1.1547005;
    vec2 q = vec2(p.x - 0.5 * yy, yy);
    vec2 ci = floor(q);
    vec2 fq = q - ci;
    float dn = step(1.0, fq.x + fq.y);

    // Triangle centroid back in the picture plane, distance from the frame centre.
    vec2 cs = ci + mix(vec2(0.3333333), vec2(0.6666667), dn);
    vec2 cr = vec2(cs.x + 0.5 * cs.y, 0.8660254 * cs.y);
    float rn = length(cr) / size;

    vec4 n = noise((ci + dn * vec2(101.0, 57.0) + 0.5) / 256.0);

    // Number of flips so far: beats * rate, every triangle shifted by a random offset or by its distance from the centre.
    // Without ripple the beat count is whole, so everything flips exactly on the beat; with ripple it runs smoothly.
    float cnt = floor(mix(floor(u_beat), u_beat, ripple) * flip + n.y * (1.0 - ripple) - rn * ripple * 3.0);
    float idx = mod(floor(n.x * 4.0) + cnt, 4.0);
    float f = 1.0 - fract(u_beat);
    float val = mix(1.0, 0.3, step(2.5, idx)) * (0.93 + 0.07 * f * f);
    vec3 col = hsv2rgb(vec3(hue + spread * idx * 0.25, 0.85, val));

    // Outline: distance to the nearest of the three edge lines of this triangle.
    vec2 g = mix(fq, vec2(1.0) - fq, dn);
    float dm = min(min(g.x, g.y), 1.0 - g.x - g.y) * 0.8660254;
    float aa = 1.5 * size / u_res.y;
    float ln = (1.0 - smoothstep(outline, outline + aa, dm)) * step(0.001, outline);
    col = mix(col, vec3(0.02), ln);
    return vec4(col, 1.0);
}
