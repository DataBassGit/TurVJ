// @name Lens
// @type effect
// @prepare
// @param mode 0 3 0 Mode (bulge/pinch/swirl/ripple)
// @param amount 0 1 0.5 Amount
// @param radius 0.1 1.2 0.6 Radius
// @param punch 0 1 0.4 Hit on beats
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// A round lens around a centre point: 0 bulge (fisheye), 1 pinch, 2 swirl (rotation grows towards the centre), 3 radial ripples.
// The strength is pulsed by the beat (punch). Falloff uses the squared distance, so only the ripple mode needs one sqrt; the swirl
// rotates with a short polynomial for sin and cos. Per frame values (1 / radius^2, strength, ripple phase) come from prepare().
// One texture read per pixel.
#ifdef TV_VERTEX

// k0 = 1 / radius^2, strength, ripple frequency, ripple phase     k1.x = 1 / aspect
void prepare()
{
    float f = 1.0 - fract(u_beat);
    float amt = amount * (1.0 + punch * f * f * 1.5);
    k0 = vec4(1.0 / (radius * radius), amt, 3.0 / radius, fract(u_time * 0.7));
    k1 = vec4(1.0 / u_aspect, 0.0, 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 c = vec2(ctrx, ctry);
    vec2 p = (uv - 0.5 - c) * vec2(u_aspect, 1.0);
    float r2 = dot(p, p);
    float t = max(1.0 - r2 * k0.x, 0.0);
    t = t * t;
    float a = k0.y;
    float md = floor(mode + 0.5);
    vec2 q;
    if (md < 0.5)
    {
        q = p * (1.0 - 0.6 * a * t);
    }
    else if (md < 1.5)
    {
        q = p * (1.0 + 0.8 * a * t);
    }
    else if (md < 2.5)
    {
        float an = 1.2 * a * t;
        float a2 = an * an;
        float cs = 1.0 + a2 * (-0.5 + a2 * (0.0416667 - a2 * 0.0013889));
        float sn = an * (1.0 + a2 * (-0.1666667 + a2 * (0.0083333 - a2 * 0.0001984)));
        q = vec2(cs * p.x - sn * p.y, sn * p.x + cs * p.y);
    }
    else
    {
        float r = sqrt(r2);
        float w = abs(fract(r * k0.z - k0.w) - 0.5) * 4.0 - 1.0;
        q = p * (1.0 + 0.25 * a * w * t);
    }
    return src(vec2(q.x * k1.x, q.y) + 0.5 + c);
}

#endif
