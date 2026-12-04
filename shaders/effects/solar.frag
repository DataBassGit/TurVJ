// @name Solarize
// @type effect
// @prepare
// @param amount 0 1 0.7 Amount
// @param thr 0.2 0.9 0.55 Thresh
// @param rot 0 1 0 Channel rotation
// @param beatinv 0 1 0.5 Invert per beat
// Solarisation: every channel follows a tent curve that rises up to the threshold and falls back down above it (the bright
// parts turn dark, like an over-exposed photographic print). Optionally the channels are rotated (R to G to B to R), and on every
// beat the picture flashes to its negative and the flash decays quickly. One texture read, a handful of multiplies;
// the reciprocals and the flash level come from prepare().
#ifdef TV_VERTEX

// k0 = 1 / thr, 1 / (1 - thr), negative flash level
void prepare()
{
    k0 = vec4(1.0 / thr, 1.0 / (1.0 - thr), beatinv * max(1.0 - fract(u_beat) * 5.0, 0.0), 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec4 s = src(uv);
    vec3 c = mix(s.rgb, s.gbr, rot);
    vec3 t = min(c * k0.x, (1.0 - c) * k0.y);
    vec3 o = mix(c, t, amount);
    o = mix(o, 1.0 - o, k0.z);
    return vec4(clamp(o, 0.0, 1.0), s.a);
}

#endif
