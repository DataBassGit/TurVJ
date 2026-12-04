// @name Transition
// @type source
// @scale 0.25
// @param speed -2 2 0.5 Speed
// @param rot 0 1 0 Angle
// @param radial 0 1 0 Circular
// @param hue 0 1 0.6 Color
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Scrolling linear/radial gradient with a cosine palette. Five trig calls, but the
// content is soft, so a quarter-size render (and bilinear upscale) is invisible.
vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    float a = rot * 6.2832;
    float lin = p.x * cos(a) + p.y * sin(a);
    float rad = length(p) * 2.0;
    float g = mix(lin * 1.5, rad, radial);
    float k = abs(fract(g - u_time * speed * 0.25) * 2.0 - 1.0);
    vec3 c = 0.5 + 0.5 * cos(6.2832 * (hue + k * 0.35 + vec3(0.0, 0.33, 0.67)));
    return vec4(c, 1.0);
}
