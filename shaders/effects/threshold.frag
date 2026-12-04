// @name Thresh / posterize
// @type effect
// @param levels 2 16 5 Levels
// @param thr 0 1 0.5 Thresh
// @param bw 0 1 0 B/W threshold
// Posterize to N levels per channel; `bw` blends towards a hard black/white threshold.
// One texture read, no trig.
vec4 render(vec2 uv)
{
    vec4 c = src(uv);
    float n = max(floor(levels + 0.5) - 1.0, 1.0);
    vec3 q = floor(c.rgb * n + 0.5) / n;
    float l = dot(c.rgb, vec3(0.299, 0.587, 0.114));
    vec3 hard = vec3(step(thr, l));
    return vec4(mix(q, hard, bw), c.a);
}
