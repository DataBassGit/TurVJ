// @name Retro: datamosh
// @type effect
// @prepare
// @param amount 0 1 0.5 Held blocks amount
// @param block 4 64 16 Block size (px)
// @param drift 0 1 0.4 Offset
// @param refresh 1 8 2 Refresh every N beats
// @param rate 0.5 12 4 Changes per second
// Broken video compression: the picture is cut into blocks, and a noise-driven decision per block and time slot makes it hold the
// old picture (displaced by a small random drift, so it smears) instead of the new one. Every N beats a short "I-frame" window
// shows the clean picture again, then the blocks freeze once more.
// IMPORTANT: prev() is the whole previous composition, not only this layer, so this is best used as a master (composition) effect.
// Per pixel: one noise read and one picture read (src or prev, chosen per block).
#ifdef TV_VERTEX

// k0.xy = noise offset of the current time slot, k0.z = 1 outside the I-frame window, 0 inside it
void prepare()
{
    float slot = floor(u_time * rate);
    float rf = floor(refresh + 0.5);
    float since = fract(u_beat / rf) * rf;
    k0 = vec4(mod(slot * 17.0, 256.0) + 0.5, mod(slot * 29.0, 256.0) + 0.5, since > 0.12 ? 1.0 : 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 cell = floor(uv * u_res / block);
    vec4 n = noise((cell + k0.xy) * 0.00390625);
    if (n.r < amount && k0.z > 0.5)
    {
        vec2 off = (n.gb - 0.5) * (0.06 * drift);
        return prev(uv + off);
    }
    return src(uv);
}

#endif
