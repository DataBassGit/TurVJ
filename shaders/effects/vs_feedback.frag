// @name Synth: feedback
// @type effect
// @param fback 0 0.99 0.8 Amount
// @param fzoom -1 1 0.3 Zoom
// @param frot -1 1 0.1 Rotation
// @param fhue 0 1 0.05 Color shift
// @param fkey 0 1 0.2 Key (thresh)
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Video feedback as a module: the layer is keyed over the previous frame of the
// whole composition, which comes back zoomed, rotated and colour-shifted.
// Two texture reads; max() and a decay below 1 keep the loop from running away.
vec4 render(vec2 uv)
{
    vec4 inp = src(uv);
    vec2 fq = uv - 0.5 - vec2(ctrx, ctry);
    fq.x *= u_aspect;
    float rot = frot * 0.08;
    fq = vec2(fq.x - fq.y * rot, fq.y + fq.x * rot) * (1.0 - fzoom * 0.08);
    fq.x /= u_aspect;
    vec3 fb = prev(fq + 0.5 + vec2(ctrx, ctry)).rgb;
    // Colour shift: rotate the three guns into each other.
    fb = mix(fb, fb.gbr, fhue);
    // Key: only the bright parts of the layer write over the feedback.
    float luma = dot(inp.rgb, vec3(0.299, 0.587, 0.114));
    float key = smoothstep(fkey * 0.8, fkey * 0.8 + 0.2, luma);
    vec3 col = max(inp.rgb * key, fb * fback);
    return vec4(col, inp.a);
}
