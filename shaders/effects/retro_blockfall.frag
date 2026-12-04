// @name Retro: block drop
// @type effect
// @param csize 4 64 16 Block size
// @param famount 0 1 0.5 Falling
// @param speed 0 4 1 Speed
// @param beatsync 0 1 0 Step per beat
// @param bevel 0 1 0.7 Emboss
// @param quant 2 16 16 Colors/channel
// @param mixo 0 1 0 Mix with original
// The picture as bevelled blocks: square cells coloured from the input at their centre. Columns keep rebuilding
// themselves: the old column slides out at the bottom one cell per tick while bricks of 2-4 cells, carrying the
// picture, fall in from the top in whole-cell steps and stack up. Fall amount sets how many columns take part in
// each cycle; at 0 it is a still bevelled mosaic. Each column runs its own cycle (3 x rows + 6 ticks), full at both ends.
// One noise read and one src read per pixel (a second src read only when mixing with the original), no trig.
vec4 render(vec2 uv)
{
    float cz = max(floor(csize + 0.5), 2.0);
    vec2 pix = uv * u_res;
    vec2 cell = floor(pix / cz);
    vec2 f = pix / cz - cell;
    float rows = ceil(u_res.y / cz);

    // Ticks: time-driven, or 1/2/4/8/16 cell steps per beat.
    float tk;
    if (beatsync > 0.5)
    {
        tk = u_beat * (speed < 0.35 ? 1.0 : (speed < 0.7 ? 2.0 : (speed < 1.4 ? 4.0 : (speed < 2.8 ? 8.0 : 16.0))));
    }
    else
    {
        tk = u_time * 12.0 * speed;
    }

    // Per column: its own phase in the cycle; per column and cycle: take part or not, brick height, landing pace.
    float per = 3.0 * rows + 6.0;
    float tt = floor(tk) + floor(fract(cell.x * 0.6180339) * per);
    float cyc = floor((tt + 0.5) / per);
    float t = tt - cyc * per;
    vec4 nz = noise((vec2(mod(cell.x, 256.0), mod(cyc, 256.0)) + 0.5) / 256.0);

    // Which picture row this cell shows (-1: empty slot).
    float srow = cell.y;
    if (nz.r < famount)
    {
        float gh = 2.0 + floor(nz.g * 2.999);
        float gs = 1.0 + floor(nz.b * 1.999);
        float ph = rows + floor(nz.a * 0.25 * rows);
        float kl = t >= ph ? floor((t - ph + 0.5) / gs) : -1.0;
        if (cell.y < (kl + 1.0) * gh)
        {
            srow = cell.y;
        }
        else if (cell.y + t < rows)
        {
            srow = cell.y + t;
        }
        else
        {
            float rel = cell.y - ph + t;
            float k = floor((rel + 0.5) / (gh + gs));
            float loc = rel - k * (gh + gs);
            srow = (k > kl && loc < gh) ? k * gh + loc : -1.0;
        }
    }

    vec4 s = src((vec2(cell.x, srow < 0.0 ? cell.y : srow) + 0.5) * cz / u_res);
    vec3 c = s.rgb;
    float lv = floor(quant + 0.5) - 1.0;
    c = floor(c * lv + 0.5) / lv;

    // Bevel: light top and left edge, dark bottom and right edge.
    float bw = max(floor(cz * 0.15), 1.0) / cz;
    float dark = max(step(1.0 - bw, f.x), step(f.y, bw));
    float lite = (1.0 - dark) * max(step(f.x, bw), step(1.0 - bw, f.y));
    vec3 col = c * (1.0 + bevel * (0.55 * lite - 0.5 * dark)) + bevel * 0.08 * lite;
    if (srow < 0.0)
    {
        col = c * 0.1 + 0.02;
    }
    if (mixo > 0.0)
    {
        col = mix(col, src(uv).rgb, mixo);
    }
    return vec4(clamp(col, 0.0, 1.0), s.a);
}
