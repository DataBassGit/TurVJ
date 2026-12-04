// @name Text (captions)
// @type source
// @text
// @prepare
// @param anim 0 9 0 Animation 0-9
// @param size 0.05 1 0.3 Size
// @param posy 0 1 0.5 Height on screen
// @param speed 0 4 1 Speed
// @param hue 0 1 0 Hue
// @param sat 0 1 0 Sat (0 = white)
// @param outl 0 1 0.4 Outline
// @param pulse 0 1 0.2 Hit per beat
// The slot's text (typed in the web interface, '|' = new line) with ten animation presets. Transparent around
// the letters, so it lies over the layers below with the Alfa blend.
//   0 stojí   1 běžící pás   2 psací stroj   3 skok na dobu   4 vlna
//   5 nájezd zdola   6 blikání na dobu   7 průlet (zoom)   8 rozsypaný signál   9 neon
// A preset is a position, size, reveal and brightness of the same picture. All of that is the same for every
// pixel, so it is worked out once per frame in prepare(); with it in render() the frame cost was 80 ms.
// Per pixel: 2 reads of the text picture (letters, and a blurred copy for the outline), 1 noise read, 1 sine.

#ifdef TV_VERTEX

float pick(float a, float k)
{
    return step(abs(a - k), 0.5);
}

// k0 = centre xy, 1 / size xy     k1 = brightness, reveal edge, wave height, wave phase
// k2 = text colour, outline blur  k3 = tear width, tear tick, tears on, outline gain
// k4 = outline colour, outline opacity
void prepare()
{
    float a = floor(anim + 0.5);
    float ta = u_text.x / max(u_text.y, 1.0);
    float nch = max(u_text.w, 1.0);
    float bt = 1.0 - fract(u_beat);
    float t = u_time * speed;
    float isTick = pick(a, 1.0);
    float isZoom = pick(a, 7.0);
    float isGlitch = pick(a, 8.0);
    float isNeon = pick(a, 9.0);

    // Size on screen as fractions of the frame; too wide a text is shrunk to fit, except on the ticker.
    float h = size * max(u_text.z, 1.0);
    float w = h * ta / u_aspect;
    float sc = mix(min(1.0, 0.94 / w), 1.0, isTick);
    sc *= 1.0 + (pulse * 0.25 + pick(a, 3.0) * 0.45) * bt * bt;
    float fade = 1.0;

    // 7: flies from far away through the viewer, again and again.
    float z = fract(t * 0.3);
    sc *= mix(1.0, 0.15 + 7.0 * z * z * z, isZoom);
    fade *= mix(1.0, smoothstep(0.0, 0.1, z) * (1.0 - smoothstep(0.75, 1.0, z)), isZoom);

    vec2 c = vec2(0.5, posy);
    // 1: runs from the right edge to the left one.
    c.x = mix(c.x, 1.0 + 0.5 * w - mod(t * 0.2, 1.0 + w), isTick);
    // 5: arrives from below after the trigger and stays.
    float e = 1.0 - clamp(t * 1.2, 0.0, 1.0);
    c.y = mix(c.y, mix(posy, -0.5 * h, e * e * e), pick(a, 5.0));

    // 2: letters appear one by one, the full text stays a while, then again.
    float shown = min(floor(mod(t * 9.0, nch + 14.0)), nch) / nch;
    float margin = 12.0 / max(u_text.x, 1.0);
    float reveal = mix(2.0, margin + shown * (1.0 - 2.0 * margin), pick(a, 2.0));

    // 6: on for the first half of every beat.  9: a tube that flickers now and then.
    fade *= mix(1.0, step(fract(u_beat), 0.5), pick(a, 6.0));
    fade *= mix(1.0, 0.3 + 0.7 * step(0.22, noise(vec2(floor(t * 16.0) + 0.5, 33.5) / 256.0).r), isNeon);

    // 8: now and then some rows are torn sideways.
    float tick = floor(t * 9.0);
    float tears = isGlitch * step(0.45, noise(vec2(tick + 0.5, 90.5) / 256.0).r);

    vec3 tint = mix(vec3(1.0), 0.5 + 0.5 * cos(6.2832 * (hue + vec3(0.0, 0.33, 0.67))), sat);
    k0 = vec4(c, 1.0 / (vec2(w, h) * sc));
    k1 = vec4(fade, reveal, pick(a, 4.0) * 0.3 * h, t * 3.0);
    k2 = vec4(tint * (1.0 + pulse * 0.4 * bt * bt), 1.5 + 3.0 * outl);
    k3 = vec4(0.25, tick, tears, step(0.01, outl) * 3.0);
    // The outline is black (a readable edge over any picture); on neon it glows in the text colour.
    k4 = vec4(tint * isNeon, mix(1.0, 0.7, isNeon));
}

#else

vec4 render(vec2 uv)
{
    vec2 p = uv - k0.xy;
    p.y += k1.z * sin(uv.x * 9.0 + k1.w);
    vec4 gn = noise(vec2(floor(uv.y * 28.0) + 0.5, k3.y + 0.5) / 256.0);
    p.x += k3.z * step(0.72, gn.g) * (gn.r - 0.5) * k3.x;
    vec2 q = p * k0.zw + 0.5;
    vec2 tc = vec2(q.x, 1.0 - q.y);
    vec2 inside = step(vec2(0.0), q) * step(q, vec2(1.0));
    float show = inside.x * inside.y * step(q.x, k1.y);
    float body = texture(u_tex, tc).r * show;
    float ring = clamp(texture(u_tex, tc, k2.w).r * k3.w, 0.0, 1.0) * show * k4.a;
    vec3 col = mix(k4.rgb, k2.rgb, body);
    return vec4(clamp(col, 0.0, 1.0), max(body, ring) * k1.x);
}

#endif
