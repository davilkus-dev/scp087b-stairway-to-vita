// world_ffp.frag: fragment stage of the Blitz3D world surface with one texture. See world_ffp.vert.
// Sampler: tex0 on texture unit 0 (DXT with mips, trilinear, set by the engine).

uniform sampler2D tex0 : TEXUNIT0;
uniform float4 stage0Mode; // texture blend, one-hot: (alpha 1, add 3, multiply 2, multiply x2 5)
uniform float stage0Alpha; // 1 if the texture has the ALPHA flag (alpha op MODULATE), else 0 (SELECTARG2)
uniform float3 fogColor;   // D3DRENDERSTATE_FOGCOLOR as 0..1
uniform float2 fogParams;  // (end / (end - start), 1 / (end - start)); no fog is (1, 0)

// One D3D texture stage, ARG1 = TEXTURE, ARG2 = CURRENT (gxscene.cpp:80-83, 186-204):
//   alpha  BLENDTEXTUREALPHA  tex * tex.a + current * (1 - tex.a)
//   add    ADD                tex + current
//   mul    MODULATE           tex * current
//   mul2x  MODULATE2X         tex * current * 2
// The colour is saturated like the D3D stage output; the alpha op is MODULATE when the texture has
// CANVAS_TEX_ALPHA and SELECTARG2 (current alpha) otherwise.
// DEVIATION(D-133): float arithmetic and one rounding at the end; D3D 7 hardware computed each stage in 8 bits.
float4 TextureStage(float4 current, float4 texel, float4 mode, float useTexelAlpha) {
	float3 blendA = float3(mode.y + mode.x * (1.0f - texel.a));
	float3 blendB = float3(mode.y + mode.x * texel.a);
	float3 rgb = current.rgb * blendA + texel.rgb * blendB + current.rgb * texel.rgb * (mode.z + 2.0f * mode.w);
	return float4(clamp(rgb, 0.0f, 1.0f), current.a * lerp(1.0f, texel.a, useTexelAlpha));
}

float4 main(float4 vcolor : COLOR, float3 vuvz : TEXCOORD0) {
	float4 shaded = TextureStage(vcolor, tex2D(tex0, vuvz.xy), stage0Mode, stage0Alpha);

	// Linear W-fog, f = clamp((end - z) / (end - start)), per pixel (gxscene.cpp:63-65, 254-257, 353-364).
	float fogFactor = clamp(fogParams.x - vuvz.z * fogParams.y, 0.0f, 1.0f);
	return float4(lerp(fogColor, shaded.rgb, fogFactor), shaded.a);
}
