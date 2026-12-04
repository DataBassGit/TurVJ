// @name Retro: floor
// @type effect
// @prepare
// @param horizon 0.1 0.9 0.45 Horizon
// @param speed -2 2 0.5 Speed
// @param turn -1 1 0.2 Rotation
// @param ceiling 0 1 0 Ceiling
// @param fog 0 1 0.5 Fog
// Console "mode 7" floor: the picture is laid on a plane that recedes to the horizon and scrolls towards the viewer; the plane
// turns slowly (turn = rotation speed, the angle is computed once per frame in prepare()). With ceiling on, the same plane is
// mirrored above the horizon, otherwise the original picture stays there as the sky. Fog fades the far tiles (they alias
// without mip levels) into a dark purple. One divide and one texture read per pixel, the picture repeats by fract().
#ifdef TV_VERTEX

// k0 = cos, sin of the plane angle, scroll offset, ceiling on     k1.x = 1 / fog distance
void prepare()
{
    float ang = u_time * turn * 0.4;
    k0 = vec4(cos(ang), sin(ang), mod(u_time * speed, 1.0), step(0.5, ceiling));
    k1 = vec4(1.0 / (0.02 + 0.5 * (1.0 - fog)), 0.0, 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    float dy = uv.y - horizon;
    if (dy > 0.0 && k0.w < 0.5)
    {
        return src(uv);
    }
    float dd = max(abs(dy), 0.0005);
    float z = 0.3 / dd;
    float tx = (uv.x - 0.5) * z;
    vec2 w = vec2(k0.x * tx - k0.y * z, k0.y * tx + k0.x * z) + vec2(0.0, k0.z);
    vec4 t = src(fract(w + 0.5));
    float f = clamp(dd * k1.x, 0.0, 1.0);
    vec3 col = mix(vec3(0.08, 0.04, 0.16), t.rgb, f);
    col *= dy > 0.0 ? 0.8 : 1.0;
    return vec4(col, t.a);
}

#endif
