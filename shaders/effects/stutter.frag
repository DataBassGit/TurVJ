// @name Stutter
// @type effect
// @prepare
// @param rate 0.25 8 2 Cycles per beat
// @param hold 0.05 0.9 0.4 Hold length
// @param zoom 0 1 0.3 Zoom on repeat
// @param chance 0 1 0.8 Probability
// Frame repeat on beat subdivisions: every cycle (rate per beat) it may, by chance, hold for the first part of the cycle (hold) and
// then shows prev() instead of src(), so the last frame freezes like a stuck video. Each repeated frame is sampled a little
// zoomed in, so the held picture creeps inwards while it is held.
// IMPORTANT: prev() is the whole previous composition, not only this layer, so this is best used as a master (composition) effect.
// The decision is made once per frame in prepare(); per pixel there is one texture read and no maths.
#ifdef TV_VERTEX

// k0.x = 1 while held, k0.y = sample scale of the repeat
void prepare()
{
    float cyc = u_beat * rate;
    float ph = fract(cyc);
    vec4 n = noise(vec2(mod(floor(cyc), 256.0) + 0.5, 0.5) / 256.0);
    float held = (ph < hold && n.r < chance) ? 1.0 : 0.0;
    k0 = vec4(held, 1.0 - zoom * 0.012, 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    if (k0.x > 0.5)
    {
        return prev((uv - 0.5) * k0.y + 0.5);
    }
    return src(uv);
}

#endif
