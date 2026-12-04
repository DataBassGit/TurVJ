// @name Tunnel
// @type source
// @scale 0.5
// @param speed -3 3 1 Speed
// @param twist 0 3 0.5 Twist
// @param tiles 0.5 6 2 Detail
// @param hue 0 1 0.6 Color
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Polar tunnel: the unit direction vector (no atan) walks on a circle in the noise texture
// while depth slides it along. Five trig calls and one read at half size.
vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    float r = max(length(p), 0.02);
    vec2 dir = p / r;
    float depth = 0.35 / r + u_time * speed;
    float a = depth * twist * 0.3;
    float ca = cos(a);
    float sa = sin(a);
    dir = vec2(dir.x * ca - dir.y * sa, dir.x * sa + dir.y * ca);
    vec4 n = noise((dir * tiles + vec2(0.0, depth * 2.0)) / 256.0);
    float v = n.r * 0.7 + n.g * 0.3;
    vec3 c = 0.5 + 0.5 * cos(6.2832 * (hue + v * 0.5 + depth * 0.03 + vec3(0.0, 0.33, 0.67)));
    float fog = smoothstep(0.0, 0.35, r);
    return vec4(c * (0.25 + 0.75 * v) * fog, 1.0);
}
