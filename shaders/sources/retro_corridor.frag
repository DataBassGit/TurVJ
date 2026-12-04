// @name Retro: corridor
// @type source
// @scale 0.25
// @param speed 0 4 1 Speed
// @param turn 0 2 0.5 Rotation speed
// @param whue 0 1 0.05 Wall color
// @param fog 0 1 0.5 Fog
// @param mapd 0 1 0.5 Map density
// Early texture-mapped corridor: a grid raycaster with 16 fixed steps, 16x16 blocky brick walls, stepped distance shading, flat floor and ceiling.
// Up to 17 noise reads per pixel but only at quarter size, which is a small pixel count; the camera glides forward through doorways while the view sways.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// What stands in map cell c: 0 = free, 1 = side wall, 2 = doorway frame (every 8th row), 3 = pillar beside the lane.
float wallat(vec2 c)
{
    float ax = abs(c.x);
    if (ax > 1.5)
    {
        return 1.0;
    }
    if (mod(c.y, 8.0) < 0.5)
    {
        return ax > 0.5 ? 2.0 : 0.0;
    }
    if (ax > 0.5)
    {
        float r = noise((c + 0.5) / 256.0).r;
        return r < mapd * 0.6 ? 3.0 : 0.0;
    }
    return 0.0;
}

vec4 render(vec2 uv)
{
    float ang = 0.55 * sin(u_time * turn);
    vec2 dir = vec2(sin(ang), cos(ang));
    vec2 plane = vec2(dir.y, -dir.x) * 0.9;
    float camx = uv.x * 2.0 - 1.0;
    vec2 rd = dir + plane * camx;
    rd = vec2(abs(rd.x) < 0.0001 ? 0.0001 : rd.x, abs(rd.y) < 0.0001 ? 0.0001 : rd.y);
    vec2 pos = vec2(0.5 + 0.2 * sin(u_time * turn * 0.7 + 1.0), 0.5 + u_time * speed * 1.5);

    // Grid walk (DDA), at most 16 cells.
    vec2 cell = floor(pos);
    vec2 dl = abs(1.0 / rd);
    vec2 stp = vec2(rd.x < 0.0 ? -1.0 : 1.0, rd.y < 0.0 ? -1.0 : 1.0);
    vec2 sd = vec2(stp.x < 0.0 ? pos.x - cell.x : cell.x + 1.0 - pos.x, stp.y < 0.0 ? pos.y - cell.y : cell.y + 1.0 - pos.y) * dl;
    float hit = 0.0;
    float side = 0.0;
    for (int i = 0; i < 16; i++)
    {
        if (sd.x < sd.y)
        {
            sd.x += dl.x;
            cell.x += stp.x;
            side = 0.0;
        }
        else
        {
            sd.y += dl.y;
            cell.y += stp.y;
            side = 1.0;
        }
        hit = wallat(cell);
        if (hit > 0.5)
        {
            break;
        }
    }
    float perp = side < 0.5 ? sd.x - dl.x : sd.y - dl.y;

    float fogd = mix(22.0, 3.0, fog);
    float vh2 = 0.9 / u_aspect;
    float dy = (uv.y - 0.5) * 2.0 * vh2;
    float ydw = dy * perp;
    vec3 col;
    if (hit > 0.5 && abs(ydw) < 0.5)
    {
        // Wall: 16x16 texels, bricks of 8x4 texels with a random shade per brick.
        float wu = fract(side < 0.5 ? pos.y + perp * rd.y : pos.x + perp * rd.x);
        vec2 tx = clamp(floor(vec2(wu, ydw + 0.5) * 16.0), 0.0, 15.0);
        float course = floor(tx.y / 4.0);
        float sh = 8.0 * mod(course, 2.0);
        float jx = mod(tx.x + sh, 16.0);
        float mort = max(step(mod(tx.y, 4.0), 0.5), step(mod(jx, 8.0), 0.5));
        vec2 bid = vec2(floor((tx.x + sh) / 8.0), course) + cell * vec2(3.0, 5.0) + vec2(side * 17.0, hit * 29.0);
        float shade = floor(noise((bid + 0.5) / 256.0).r * 3.0) * 0.5;
        float hoff = hit > 2.5 ? 0.55 : (hit > 1.5 ? 0.12 : 0.0);
        vec3 base = hsv2rgb(vec3(whue + hoff, 0.55, 0.5 + 0.22 * shade));
        base = mix(base, base * 0.35, mort);
        float ls = floor(clamp(1.0 - perp / fogd, 0.0, 1.0) * 5.0 + 0.5) / 5.0;
        col = base * ls * (side > 0.5 ? 0.75 : 1.0);
    }
    else
    {
        // Floor and ceiling: flat colours that fade in steps with distance.
        float rowd = 0.5 / max(abs(dy), 0.002);
        float fl = floor(clamp(1.0 - rowd / fogd, 0.0, 1.0) * 5.0 + 0.5) / 5.0;
        col = (uv.y < 0.5 ? vec3(0.32, 0.26, 0.2) : vec3(0.1, 0.14, 0.3)) * fl;
    }
    return vec4(col, 1.0);
}
