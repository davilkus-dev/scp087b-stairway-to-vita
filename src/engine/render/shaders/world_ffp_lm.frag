// world_ffp_lm.frag: world_ffp.frag with a second stage whose CURRENT is the first stage's output
// (the lightmap multiplies the lit, textured wall; endingScene.b3d, blend 2 on both textures).

uniform sampler2D tex0 : TEXUNIT0;
uniform sampler2D tex1 : TEXUNIT1;
uniform float4 stage0Mode;
uniform float stage0Alpha;
uniform float4 stage1Mode;
uniform float stage1Alpha;
uniform float3 fogColor;
uniform float2 fogParams;

// Same function as in world_ffp.frag (equations and DEVIATION(D-133) are described there).
float4 TextureStage(float4 current, float4 texel, float4 mode, float useTexelAlpha) {
	float3 blendA = float3(mode.y + mode.x * (1.0f - texel.a));
	float3 blendB = float3(mode.y + mode.x * texel.a);
	float3 rgb = current.rgb * blendA + texel.rgb * blendB + current.rgb * texel.rgb * (mode.z + 2.0f * mode.w);
	return float4(clamp(rgb, 0.0f, 1.0f), current.a * lerp(1.0f, texel.a, useTexelAlpha));
}

float4 main(float4 vcolor : COLOR, float3 vuvz : TEXCOORD0, float2 vuv1 : TEXCOORD1) {
	float4 shaded = TextureStage(vcolor, tex2D(tex0, vuvz.xy), stage0Mode, stage0Alpha);
	shaded = TextureStage(shaded, tex2D(tex1, vuv1), stage1Mode, stage1Alpha);

	float fogFactor = clamp(fogParams.x - vuvz.z * fogParams.y, 0.0f, 1.0f);
	return float4(lerp(fogColor, shaded.rgb, fogFactor), shaded.a);
}
