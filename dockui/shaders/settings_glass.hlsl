// Keep the production lens and rim for small controls. The larger sidebar
// has a different material balance so its text can sit on a quieter surface.
#include "glass.hlsl"

float4 CapsuleGlass(VSOut input, float d, float s)
{
    float4 base = PSMain(input);
    float inside = -d / s;
    bool dark = tone.y > 0.5;
    float opaque = dark ? smoothstep(0.55, 1.0, tint.r) : 0.0;
    if (inside <= 0.0 && opaque == 0.0) return base;

    // Leave the production bevel intact. Suppress busy content behind the
    // label, using fades from the bevel to the face instead of painting a rim.
    float2 screen = placement.xy + input.pos.xy;
    float3 sharp = SampleSharp(screen);
    float3 blur = SampleBlur(screen);
    float2 dy = float2(0.0, 4.0 * s);
    float3 detailAbove = abs(SampleSharp(screen - dy) - SampleBlur(screen - dy));
    float3 detailBelow = abs(SampleSharp(screen + dy) - SampleBlur(screen + dy));
    float3 residual = max(abs(sharp - blur), 0.5 * (detailAbove + detailBelow));
    float detail = smoothstep(0.06, 0.30, dot(residual, kLuma));
    float face = smoothstep(2.0, 9.0, inside);
    float tintAmount = smoothstep(0.38, 1.0, tint.r);
    float diffusion = saturate(0.72 * detail + 0.54 * tintAmount);
    float3 veil = dark ? float3(0.16, 0.16, 0.17) : float3(0.96, 0.95, 0.94);
    float3 diffused = lerp(blur * mixing.z, veil, dark ? 0.08 : 0.36);
    float3 col = lerp(base.rgb, diffused * base.a, diffusion * face);
    col = lerp(col, veil * base.a, tintAmount * lerp(0.22, 0.56, face));
    if (extra.w == 2 && !dark)
        col = lerp(col, (blur * 0.90 + 0.10) * base.a, 0.72 * smoothstep(0.0, 3.0, inside));
    float edgeLight = exp(-inside / 3.2) * (dark ? 0.064 : 0.035);
    col += base.a * edgeLight * (0.55 + 0.45 * blur);
    // Keep the tinted capsule's antialiasing and soften the bevel into a uniform frosted face.
    float3 matte = lerp(blur, veil, 0.88);
    col = lerp(inside <= 0.0 ? base.rgb : col, matte * base.a, opaque);
    return float4(clamp(col, 0.0, base.a), base.a);
}

float4 SidebarGlass(float2 pix, float2 p, float d, float s)
{
    float aa = max(fwidth(d), 0.65);
    float coverage = 1.0 - smoothstep(-aa, aa, d);
    if (d >= 6.0 * s) return 0.0;

    // Only the boundary facing the content pane has an exposed glass edge.
    float2 screen = placement.xy + pix;
    float rightDistance = (plate.z - p.x) / s;
    float inside = max(rightDistance, 0.0);
    float outside = max(-rightDistance, 0.0);
    float3 adjacent = SampleBlur(screen + float2((rightDistance + 15.0) * s, 0.0));
    float3 hue = adjacent - dot(adjacent, kLuma);
    float shadow = step(rightDistance, 0.0) * exp(-outside / 1.65) * 0.055 * (1.0 - coverage) * (1.0 - smoothstep(3.0, 6.0, outside));
    float3 shadowColor = saturate(0.20 + 0.30 * hue) * shadow;
    if (coverage <= 0.0) return float4(shadowColor, shadow) * placement.w;

    float bevel = 1.0 - smoothstep(0.0, 8.0, inside);
    float2 sp = screen - float2(bevel * bevel * 4.0 * s, 0.0);
    // The composed window has transparent pixels outside its rounded corners.
    // Sample the opaque sidebar base beyond the corner and blur footprint.
    if (extra.w == 1) sp.x = max(sp.x, sharpMap.x + 72.0 * s);
    float3 blur = SampleBlur(sp);
    float appearance = saturate(tint.r);
    bool dark = tone.y > 0.5;
    float3 neutral = dark ? float3(0.125, 0.125, 0.135) : float3(0.941, 0.935, 0.928);
    // Maintain the luminance of the text surface across light and dark backgrounds.
    float backdropLuma = dot(blur, kLuma);
    float clearVeil = dark ? lerp(0.34, 0.74, smoothstep(0.18, 0.82, backdropLuma))
                           : lerp(0.78, 0.52, smoothstep(0.08, 0.72, backdropLuma));
    float veil = lerp(clearVeil, dark ? 0.94 : 0.96, appearance);
    float3 col = lerp(blur, neutral, veil);
    col += exp(-inside / 13.0) * (hue * 0.12 + 0.029 * (dark ? 1.0 : 0.65));
    col += exp(-inside / 0.85) * (dark ? 0.026 : 0.012);
    col *= 1.0 - exp(-abs(inside - 1.0) / 0.75) * (dark ? 0.055 : 0.018);
    return float4(saturate(col) * coverage + shadowColor, coverage + shadow) * placement.w;
}

float4 PSSettings(VSOut input) : SV_Target
{
    float2 p = input.pos.xy - plate.xy;
    if (extra.w == 1)
    {
        float2 uv = (placement.xy + input.pos.xy - sharpMap.xy) * sharpMap.zw;
        float windowMask = SharpTex.SampleLevel(LinearClamp, uv, 0).a;
        return windowMask * SidebarGlass(input.pos.xy, p, PlateSdf(p), placement.z);
    }
    if (extra.w == 2) return CapsuleGlass(input, PlateSdf(p), placement.z);
    return PSMain(input);
}
