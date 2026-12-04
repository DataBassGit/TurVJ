// @name Particles
// @type source
// @scale 0.5
// @param speed 0 3 1 Speed
// @param dirk 0 1 0.75 Dir
// @param densk 0.05 1 0.5 Amount
// @param sizek 0.3 2 1 Size
// @param hue 0 1 0.55 Color
// @param pulse 0 1 0.5 Hit
// Falling or rising sparks / snow in three parallax layers; each layer is a grid of cells with one noise read
// per pixel that decides if the cell holds a dot. Three reads, one sin and one cos per pixel, half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 p0 = uv * vec2(u_aspect, 1.0);
    float ang = dirk * 6.2831853;
    vec2 mv = vec2(cos(ang), sin(ang));
    float t = u_time * speed;
    float f = 1.0 - fract(u_beat);
    float boost = 1.0 + pulse * f * 0.8;
    vec3 col = vec3(0.0);
    for (int i = 0; i < 3; i++) {
        float fi = float(i);
        float sc = 7.0 + 5.0 * fi;
        vec2 p = p0 * sc - mv * t * (2.0 - 0.4 * fi);
        vec2 ip = floor(p);
        vec2 fp = fract(p);
        vec4 n = noise((ip + vec2(fi * 53.0, fi * 97.0) + 0.5) / 256.0);
        vec2 pos = 0.25 + 0.5 * n.xy;
        float rad = min((0.1 + 0.14 * n.w) * sizek * (1.0 - 0.18 * fi), 0.25);
        float d = length(fp - pos);
        float spark = 1.0 - smoothstep(0.0, rad, d);
        spark = spark * spark * step(n.z, densk);
        float twk = 0.65 + 0.35 * abs(fract(n.w * 5.0 + u_time * 0.7) * 2.0 - 1.0);
        vec3 pc = hsv2rgb(vec3(hue + 0.08 * fi + n.w * 0.1, 0.35, 1.0));
        col += pc * spark * twk * (1.0 - 0.2 * fi) * boost;
    }
    return vec4(min(col, vec3(1.0)), 1.0);
}
