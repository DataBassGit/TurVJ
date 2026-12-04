// @name Checkerboard
// @type source
// @param cells 1 30 8 Squares
// @param spin -2 2 0.2 Rotation
// @param pulse 0 1 0.5 Zoom on beats
// @param lines 0 1 0 Grid
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Rotating checkerboard that fades into a line grid, zoom-pumped by the beat. Only two
// trig calls (the rotation) and no texture reads, so full size is fine.
vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    float a = u_time * spin;
    float ca = cos(a);
    float sa = sin(a);
    p = mat2(ca, sa, -sa, ca) * p;
    float f = 1.0 - fract(u_beat);
    vec2 q = p * cells * (1.0 + pulse * 0.6 * f * f);
    float chk = mod(floor(q.x) + floor(q.y), 2.0);
    vec2 d = abs(fract(q) - 0.5);
    float ln = smoothstep(0.42, 0.5, max(d.x, d.y));
    float v = mix(chk, ln, lines);
    vec3 col = mix(vec3(0.04), vec3(1.0), v);
    return vec4(col, 1.0);
}
