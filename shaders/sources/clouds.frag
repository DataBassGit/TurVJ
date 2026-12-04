// @name Clouds
// @type source
// @scale 0.25
// @param speed 0 2 0.5 Speed
// @param cloudsz 0.5 6 2 Scale
// @param coverage 0 1 0.5 Coverage
// @param hue 0 1 0.6 Color
// Three octaves of noise() drifting at different speeds, thresholded into clouds.
// Three texture reads and no trig; soft content, so a quarter-size render is enough.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 p = uv * vec2(u_aspect, 1.0) * cloudsz * 3.0;
    float t = u_time * speed * 0.8;
    float n = 0.5 * noise((p + vec2(t, 0.0)) / 256.0).r +
              0.3 * noise((p * 2.1 + vec2(17.0 + t * 1.4, 5.0 + t * 0.4)) / 256.0).g +
              0.2 * noise((p * 4.3 + vec2(31.0 + t * 2.0, 9.0 - t * 0.6)) / 256.0).b;
    float lo = 0.7 - 0.5 * coverage;
    float dens = smoothstep(lo, lo + 0.3, n);
    vec3 sky = hsv2rgb(vec3(hue, 0.6, 0.35));
    vec3 cloud = hsv2rgb(vec3(hue, 0.2, 1.0));
    return vec4(mix(sky, cloud, dens), 1.0);
}
