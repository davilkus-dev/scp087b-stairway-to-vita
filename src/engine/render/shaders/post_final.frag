// post_final.frag: final pass to the display with display gamma, rgb ^ (1 / gamma) (plan section 8,
// item 8). invGamma = 1 / gamma; the default gamma 1.0 is the identity. A new console setting, separate
// from the original Brightness (which is AmbientLight). Vertex stage: fullscreen.vert.

uniform sampler2D tex0 : TEXUNIT0;
uniform float invGamma;

float4 main(float2 vuv : TEXCOORD0) {
	float3 rgb = max(tex2D(tex0, vuv).rgb, float3(0.0f, 0.0f, 0.0f));
	return float4(pow(rgb, float3(invGamma, invGamma, invGamma)), 1.0f);
}
