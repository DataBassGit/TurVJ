// @name Vignette
// @type effect
// @param strength 0 1 0.6 Amount
// @param reach 0.3 2 1.2 Range
// @param soft 0 1 0.5 Softness
// @param roundv 0 1 1 Roundness
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Darkens the frame edges with a smoothstep of the distance from the centre.
// One texture read and a sqrt.
vec4 render(vec2 uv)
{
    vec4 c = src(uv);
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(mix(1.0, u_aspect, roundv), 1.0) * 2.0;
    float d = length(p);
    float edgeOut = reach;
    float edgeIn = reach * (0.95 - 0.85 * soft);
    float v = smoothstep(edgeIn, edgeOut, d);
    return vec4(c.rgb * (1.0 - strength * v), c.a);
}
