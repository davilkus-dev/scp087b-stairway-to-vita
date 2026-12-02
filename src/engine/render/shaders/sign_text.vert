// sign_text.vert: glyph quads on a floor sign (plan section 10, D-131). Same attributes as world_ffp
// (position 3 floats, uv0 2 floats = atlas coordinates), same mvp convention and eye-depth fog.
//
// Blitz draws black text as RGB (0, 0, 16) (gxfont.cpp:34-36). The original sign texture holds that
// colour as a texel, so it is lit like any other texel: the text colour is multiplied by the lit
// vertex colour (texture stage MODULATE, gxscene.cpp:192), exactly as for sign.jpg.

uniform float4x4 mvp;
uniform float3 ambient;
uniform float4 brushColor;

void main(
	float3 position,
	float2 uv0,
	float4 out vcolor : COLOR,
	float3 out vuvz : TEXCOORD0,
	float4 out clipPosition : POSITION
) {
	float4 clipPos = mul(float4(position, 1.0f), mvp);
	float3 lit = clamp(ambient * brushColor.rgb, 0.0f, 1.0f);
	vcolor = float4(lit * float3(0.0f, 0.0f, 16.0f / 255.0f), brushColor.a);
	vuvz = float3(uv0, clipPos.w);
	clipPosition = clipPos;
}
