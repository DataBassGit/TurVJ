// @name Kaleidoscope
// @type effect
// @param seg 2 16 6 Segments
// @param spin -1 1 0.1 Rotation
// @param zoomk 0.3 3 1 Zoom
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Folds the picture into N mirrored wedges. One atan per pixel (polynomial sine/cosine
// for the rest) and one texture read.
float sinT(float t)
{
    float x = fract(t + 0.5) * 2.0 - 1.0;
    float s = 4.0 * x * (1.0 - abs(x));
    return 0.225 * (s * abs(s) - s) + s;
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    float r = length(p);
    float n = floor(seg + 0.5);
    float sector = 6.2832 / n;
    float a = atan(p.y, p.x + 0.0001) + spin * u_time;
    a = mod(a, sector);
    a = abs(a - 0.5 * sector);
    float t = a * 0.159155;
    vec2 q = r * vec2(sinT(t + 0.25), sinT(t)) / zoomk;
    return src(q / vec2(u_aspect, 1.0) + 0.5);
}
