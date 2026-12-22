// world_ffp_bump.frag: world_ffp.frag with the lit colour scaled by the relief of a normal map (OB-002, D-183).
// Samplers: tex0 on unit 0 (the wall), tex1 on unit 1 (the normal map: x in alpha, y in green, tools/assets/normal_maps.py).

uniform sampler2D tex0 : TEXUNIT0;
uniform sampler2D tex1 : TEXUNIT1;
uniform float4 stage0Mode;
uniform float stage0Alpha;
uniform float bumpStrength;
uniform float3 fogColor;
uniform float2 fogParams;

// Same function as in world_ffp.frag (equations and DEVIATION(D-133) are described there).
float4 TextureStage(float4 current, float4 texel, float4 mode, float useTexelAlpha) {
	float3 blendA = float3(mode.y + mode.x * (1.0f - texel.a));
	float3 blendB = float3(mode.y + mode.x * texel.a);
	float3 rgb = current.rgb * blendA + texel.rgb * blendB + current.rgb * texel.rgb * (mode.z + 2.0f * mode.w);
	return float4(clamp(rgb, 0.0f, 1.0f), current.a * lerp(1.0f, texel.a, useTexelAlpha));
}

float4 main(float4 vcolor : COLOR, float3 vuvz : TEXCOORD0, float2 vbump : TEXCOORD1, float3 vlight : TEXCOORD2) {
	float4 shaded = TextureStage(vcolor, tex2D(tex0, vuvz.xy), stage0Mode, stage0Alpha);

	// The slopes of the map (x, y of its unit normal), the direction to the light in the same axes, and the change of
	// N.L against the flat wall: dot(n.xy, l.xy) + (n.z - 1) * l.z, with n.z - 1 taken as -|n.xy|^2 / 2. A flat texel gives
	// exactly 1, so the wall's mean brightness stays; a light from behind the surface adds nothing through l.z.
	float2 slope = tex2D(tex1, vbump).ag * 2.0f - 1.0f;
	float3 toLight = normalize(vlight);
	float relief = dot(slope, toLight.xy) - 0.5f * dot(slope, slope) * max(toLight.z, 0.0f);
	shaded.rgb = clamp(shaded.rgb * (1.0f + bumpStrength * relief), 0.0f, 1.0f);

	float fogFactor = clamp(fogParams.x - vuvz.z * fogParams.y, 0.0f, 1.0f);
	return float4(lerp(fogColor, shaded.rgb, fogFactor), shaded.a);
}
