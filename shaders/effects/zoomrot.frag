// @name Zoom + rotation
// @type effect
// @param zoomv 0.25 4 1 Zoom
// @param rotv -0.5 0.5 0 Rotation
// @param spin -1 1 0 Rotation speed
// @param wrapmode 0 2 1 Borders 0-2
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Zoom and rotation about the centre; edges: 0 clamp, 1 repeat, 2 mirror.
// One texture read, polynomial sine/cosine instead of trig calls.
float sinT(float t)
{
    float x = fract(t + 0.5) * 2.0 - 1.0;
    float s = 4.0 * x * (1.0 - abs(x));
    return 0.225 * (s * abs(s) - s) + s;
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0) / zoomv;
    float t = rotv + spin * u_time * 0.1;
    float c = sinT(t + 0.25);
    float s = sinT(t);
    p = vec2(p.x * c - p.y * s, p.x * s + p.y * c);
    vec2 q = p / vec2(u_aspect, 1.0) + 0.5 + vec2(ctrx, ctry);
    float w = floor(wrapmode + 0.5);
    if (w == 1.0) {
        q = fract(q);
    } else if (w == 2.0) {
        q = 1.0 - abs(fract(q * 0.5) * 2.0 - 1.0);
    }
    return src(q);
}
