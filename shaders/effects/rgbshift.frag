// @name RGB shift
// @type effect
// @param amount 0 0.08 0.01 Offset
// @param tilt 0 1 0 Angle
// @param kick 0 0.08 0 Hit per beat
// Chromatic aberration: red and blue read along an angle, green stays. Three texture reads;
// the angle uses a cheap polynomial sine instead of sin()/cos().
float sinT(float t)
{
    float x = fract(t + 0.5) * 2.0 - 1.0;
    float s = 4.0 * x * (1.0 - abs(x));
    return 0.225 * (s * abs(s) - s) + s;
}

vec4 render(vec2 uv)
{
    float k = amount + kick * (1.0 - fract(u_beat));
    vec2 d = vec2(sinT(tilt + 0.25), sinT(tilt)) * k * vec2(1.0 / u_aspect, 1.0);
    vec4 c = src(uv);
    float r = src(uv + d).r;
    float b = src(uv - d).b;
    return vec4(r, c.g, b, c.a);
}
