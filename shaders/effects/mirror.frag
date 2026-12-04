// @name Mirror
// @type effect
// @param mirmode 0 4 0 Mode 0-4
// @param centre -0.5 0.5 0 Axis center
// @param centrey -0.75 0.75 0 Axis center Y
// Mirror modes: 0 left->right, 1 bottom->top, 2 quad, 3 right->left, 4 top->bottom.
// One texture read, only coordinate folding.
vec4 render(vec2 uv)
{
    float m = floor(mirmode + 0.5);
    float cx = 0.5 + centre;
    float cy = 0.5 + centrey;
    vec2 p = uv;
    if (m == 0.0 || m == 2.0) {
        p.x = cx - abs(uv.x - cx);
    }
    if (m == 3.0) {
        p.x = cx + abs(uv.x - cx);
    }
    if (m == 1.0 || m == 2.0) {
        p.y = cy - abs(uv.y - cy);
    }
    if (m == 4.0) {
        p.y = cy + abs(uv.y - cy);
    }
    return src(p);
}
