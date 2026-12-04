// @name Mapping: isometric cubes
// @type source
// @scale 0.5
// @param size 3 20 8 Size
// @param speed 0 3 1 Wave speed
// @param hue 0 1 0.58 Hue
// @param spread 0 1 0.3 Hue spread
// @param steps 0 1 0.4 Rotate per beat
// @param edge 0 0.1 0.025 Lines
// Tumbling-blocks pattern for projection mapping: a hexagon lattice, every hexagon split into top, left and right rhombus
// (three flat shades of one hue). On each beat a share of the cubes "turns" (the three shades cycle); a wave of hue travels across.
// Two noise reads per pixel (one per cube, one per cube and beat), pure arithmetic otherwise, no trigonometry; half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5) * vec2(u_aspect, 1.0) * size;
    vec2 rr = vec2(1.0, 1.7320508);
    vec2 hh = rr * 0.5;
    vec2 ga = mod(p, rr) - hh;
    vec2 gb = mod(p - hh, rr) - hh;
    vec2 gv = dot(ga, ga) < dot(gb, gb) ? ga : gb;
    vec2 ctr = p - gv;
    vec2 ci = vec2(floor(ctr.x * 2.0 + 0.5), floor(ctr.y * 1.1547005 + 0.5));

    float bn = mod(floor(u_beat), 61.0);
    vec4 n = noise((ci + 0.5) / 256.0);
    vec4 m = noise((ci + 0.5 + vec2(bn * 37.0, bn * 17.0)) / 256.0);

    // Face of this cube: 0 = top rhombus, 1 = left, 2 = right.
    float top = step(abs(gv.x) * 0.57735027, gv.y);
    float fid = mix(mix(1.0, 2.0, step(0.0, gv.x)), 0.0, top);
    // A cube turns on this beat when its beat noise falls under "steps": its shades move one or two faces on.
    float turn = step(m.x, steps) * (1.0 + floor(m.y * 2.0));
    float idx = mod(fid + floor(n.x * 3.0) + turn, 3.0);
    float shade = 1.0 - 0.38 * step(0.5, idx) - 0.28 * step(1.5, idx);

    // Hue wave: a triangle wave across the lattice that slides with time.
    float wv = abs(fract(ctr.x * 0.05 + ctr.y * 0.03 - u_time * speed * 0.1) - 0.5) * 2.0;
    float f = 1.0 - fract(u_beat);
    vec3 col = hsv2rgb(vec3(hue + spread * wv * 0.5 + n.y * 0.03, 0.85, shade * (0.92 + 0.08 * f * f)));

    // Lines: hexagon outline plus the three inner edges (two up-slanting rays and one straight down).
    float d = max(dot(abs(gv), vec2(0.5, 0.8660254)), abs(gv.x));
    float dIn = min(abs(gv.y - 0.57735027 * abs(gv.x)) * 0.8660254, mix(1.0, abs(gv.x), step(gv.y, 0.0)));
    float dm = min(dIn, 0.5 - d);
    float aa = 1.5 * size / u_res.y;
    float ln = (1.0 - smoothstep(edge, edge + aa, dm)) * step(0.001, edge);
    col = mix(col, vec3(0.02), ln);
    return vec4(col, 1.0);
}
