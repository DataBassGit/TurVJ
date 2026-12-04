// @name Retro: maze
// @type source
// @scale 0.25
// @filter nearest
// @param gridn 7 21 11 Grid size
// @param bdens 0 1 0.55 Block density
// @param brate 0 4 1 Blasts per beat
// @param palet 0 1 0 Palette
// @param pulse 0 1 0.5 Hit
// Top-down grid arena: fixed pillars on a checker floor, random soft blocks, and cross-shaped blasts that go off on the beat.
// Five noise reads per pixel (one for the blocks, three live blasts, one pending bomb), no trig; half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 rn4(vec2 tile)
{
    return noise((tile + 0.5) / 256.0);
}

// Blast number bi: centre tile (always on an odd column, so never inside a pillar) and arm length.
vec4 blastat(float bi, float cols, float rows)
{
    vec4 br = rn4(vec2(bi, 70.0));
    float cx = 1.0 + 2.0 * floor(br.r * 0.999 * (cols - 1.0) * 0.5);
    float cy = 1.0 + floor(br.g * 0.999 * (rows - 2.0));
    float arm = 1.0 + floor(br.b * 3.0);
    return vec4(cx, cy, arm, 0.0);
}

vec4 render(vec2 uv)
{
    float rows = 2.0 * floor(gridn * 0.5) + 1.0;
    float ts = max(floor(u_res.y / rows), 2.0);
    float nfit = floor(u_res.x / ts);
    float cols = nfit - 1.0 + mod(nfit, 2.0);
    vec2 org = floor((u_res - vec2(cols, rows) * ts) * 0.5);
    vec2 pos = uv * u_res - org;
    vec2 tl = floor(pos / ts);
    vec2 l = floor(pos - tl * ts);
    vec3 col = vec3(0.02, 0.02, 0.06);
    if (tl.x >= 0.0 && tl.x < cols && tl.y >= 0.0 && tl.y < rows)
    {
        vec2 ld = l / ts;
        float bt = 1.0 - fract(u_beat);
        float bw = max(floor(ts / 8.0), 1.0);
        float lite = clamp(step(l.x, bw - 0.5) + step(ts - bw - 0.5, l.y), 0.0, 1.0);
        float dark = clamp(step(ts - bw - 0.5, l.x) + step(l.y, bw - 0.5), 0.0, 1.0);
        float bev = lite * 0.3 - dark * 0.3;

        // Floor: two-tone checker that lights up on the beat.
        float chk = mod(tl.x + tl.y, 2.0);
        col = hsv2rgb(vec3(0.33 + palet, 0.45, mix(0.38, 0.3, chk) * (1.0 + pulse * 0.35 * bt * (1.0 - chk))));

        // Walls: border and pillars (both coordinates even).
        float edgeW = step(tl.x, 0.5) + step(cols - 1.5, tl.x) + step(tl.y, 0.5) + step(rows - 1.5, tl.y);
        float pil = step(mod(tl.x, 2.0), 0.5) * step(mod(tl.y, 2.0), 0.5);
        float wall = min(edgeW + pil, 1.0);
        if (wall > 0.5)
        {
            vec3 wc = edgeW > 0.5 ? hsv2rgb(vec3(0.6 + palet, 0.4, 0.28)) : hsv2rgb(vec3(0.6 + palet, 0.15, 0.75));
            col = wc * (1.0 + bev);
        }

        // Soft blocks: a new random layout every 32 beats, spawn corners kept clear.
        float ep = floor(u_beat / 32.0);
        vec4 sr = rn4(tl + vec2(ep * 17.0, ep * 5.0));
        float mx = min(tl.x - 1.0, cols - 2.0 - tl.x);
        float my = min(tl.y - 1.0, rows - 2.0 - tl.y);
        float clear = step(mx + my, 2.5);
        float soft = (1.0 - wall) * (1.0 - clear) * step(sr.r + 0.001, bdens);
        if (soft > 0.5)
        {
            vec3 sc = hsv2rgb(vec3(0.07 + palet, 0.6, 0.85));
            float seam = max(step(abs(l.x - (ts * 0.5 - 0.5)), bw * 0.5), step(abs(l.y - (ts * 0.5 - 0.5)), bw * 0.5));
            col = mix(sc, sc * 0.45, seam) * (1.0 + bev);
        }

        // Blasts: up to three alive at once, plus the bomb that will go off next.
        float rate = max(brate, 0.001);
        float on = step(0.05, brate);
        float lifeb = min(0.9, 2.9 / max(brate, 0.1));
        float flame = 0.0;
        float core = 0.0;
        for (int s = 0; s < 3; s++)
        {
            float bi = floor(u_beat * rate) - float(s);
            float age = u_beat - bi / rate;
            float alive = on * step(0.0, age) * step(age, lifeb);
            vec4 bl = blastat(bi, cols, rows);
            float dx = abs(tl.x - bl.x);
            float dy = abs(tl.y - bl.y);
            float w = 0.08 + 0.3 * (1.0 - abs(2.0 * age / lifeb - 1.0));
            float inb = step(1.0, tl.x) * step(tl.x, cols - 2.0) * step(1.0, tl.y) * step(tl.y, rows - 2.0);
            float hz = step(dy, 0.5) * step(dx, bl.z + 0.5) * step(0.5, mod(bl.y, 2.0));
            float vt = step(dx, 0.5) * step(dy, bl.z + 0.5);
            float fh = hz * step(abs(ld.y - 0.5), w);
            float fv = vt * step(abs(ld.x - 0.5), w);
            float ch = hz * step(abs(ld.y - 0.5), w * 0.5);
            float cv = vt * step(abs(ld.x - 0.5), w * 0.5);
            flame = max(flame, alive * inb * max(fh, fv));
            core = max(core, alive * inb * max(ch, cv));
        }
        vec4 bn = blastat(floor(u_beat * rate) + 1.0, cols, rows);
        vec2 bd = ld - 0.5;
        float brad = 0.28 + 0.06 * step(0.5, fract(fract(u_beat * rate) * 4.0));
        float isb = on * step(abs(tl.x - bn.x), 0.5) * step(abs(tl.y - bn.y), 0.5) * step(dot(bd, bd), brad * brad);
        if (isb > 0.5)
        {
            col = mix(vec3(0.04, 0.04, 0.08), vec3(0.5, 0.5, 0.6), step(dot(bd - vec2(-0.1, 0.1), bd - vec2(-0.1, 0.1)), 0.004));
        }
        if (flame > 0.5)
        {
            col = mix(vec3(1.0, 0.4, 0.05), vec3(1.0, 0.95, 0.5), core);
        }
    }
    return vec4(col, 1.0);
}
