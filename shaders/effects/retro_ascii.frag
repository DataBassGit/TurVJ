// @name Retro: chars
// @type effect
// @param cell 6 16 8 Cell width (px)
// @param cmode 0 3 1 Color (source/green/amber/white)
// @param tele 0 1 0 Teletext
// @param contrast 0.5 3 1.4 Contrast
// @param invert 0 1 0 Inversion
// Character mosaic: cells of 8x12 pixels (width set by the parameter, height 1.5 times that), the brightness of the cell centre picks
// one of 10 glyphs of rising density from 5x7 bitmaps packed into integers (rows 0-3 in GA, rows 4-6 in GB, bit = row*5+column).
// Teletext mode swaps the glyphs for a 2x3 block mosaic in 8 colours. One texture read per pixel.
const int GA[10] = int[10](0, 0, 4096, 458752, 1020032, 31744, 480384, 359744, 718382, 1048575);
const int GB[10] = int[10](0, 128, 128, 0, 132, 31, 149, 351, 14397, 32767);

vec4 render(vec2 uv)
{
    float cw = floor(cell + 0.5);
    vec2 cs = vec2(cw, floor(cw * 1.5 + 0.5));
    vec2 px = uv * u_res;
    vec2 cc = floor(px / cs);
    vec2 lc = px / cs - cc;
    vec4 s = src((cc + 0.5) * cs / u_res);
    float l = clamp((dot(s.rgb, vec3(0.299, 0.587, 0.114)) - 0.5) * contrast + 0.5, 0.0, 1.0);
    l = mix(l, 1.0 - l, floor(invert + 0.5));
    float cm = floor(cmode + 0.5);
    float on;
    vec3 fg;
    vec3 bg = vec3(0.0);

    if (floor(tele + 0.5) > 0.5)
    {
        // Two columns, three rows of blocks; the lit order of the six blocks is packed 3 bits each (0,3,5,1,4,2).
        int sx = int(floor(lc.x * 2.0));
        int sy = min(int(floor((1.0 - lc.y) * 3.0)), 2);
        int ord = (82776 >> ((sx + 2 * sy) * 3)) & 7;
        on = step((float(ord) + 0.5) / 6.0, l);
        fg = step(vec3(0.55), s.rgb / max(max(s.r, max(s.g, s.b)), 0.05));
    }
    else
    {
        int gi = int(clamp(floor(l * 9.999), 0.0, 9.0));
        int gx = int(floor(lc.x * 7.0)) - 1;
        int gy = int(floor((1.0 - lc.y) * 9.0)) - 1;
        float ok = float(gx >= 0 && gx < 5 && gy >= 0 && gy < 7);
        int cx = clamp(gx, 0, 4);
        int cy = clamp(gy, 0, 6);
        int bits = cy < 4 ? (GA[gi] >> (cy * 5 + cx)) : (GB[gi] >> ((cy - 4) * 5 + cx));
        on = float(bits & 1) * ok;
        if (cm < 0.5)
        {
            fg = clamp(s.rgb * 1.3, 0.0, 1.0);
        }
        else if (cm < 1.5)
        {
            fg = vec3(0.25, 1.0, 0.4);
            bg = vec3(0.0, 0.035, 0.01);
        }
        else if (cm < 2.5)
        {
            fg = vec3(1.0, 0.69, 0.1);
        }
        else
        {
            fg = vec3(0.95);
        }
    }
    return vec4(mix(bg, fg, on), s.a);
}
