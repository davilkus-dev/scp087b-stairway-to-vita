// sign_text.frag: black glyph coverage from the Pretext atlas (A8, coverage in .a), alpha-blended by the
// engine (SRCALPHA, INVSRCALPHA), with the same linear W-fog as world_ffp. With that blend the pixel is
// f * (c * T + (1 - c) * sign) + (1 - f) * fog, which is the original baked sign texture fogged, for black
// and for white fog (plan section 10, item 3). T is the lit (0, 0, 16) of sign_text.vert.

uniform sampler2D tex0 : TEXUNIT0;
uniform float3 fogColor;
uniform float2 fogParams;

float4 main(float4 vcolor : COLOR, float3 vuvz : TEXCOORD0) {
	float coverage = tex2D(tex0, vuvz.xy).a;
	float fogFactor = clamp(fogParams.x - vuvz.z * fogParams.y, 0.0f, 1.0f);
	return float4(lerp(fogColor, vcolor.rgb, fogFactor), vcolor.a * coverage);
}
