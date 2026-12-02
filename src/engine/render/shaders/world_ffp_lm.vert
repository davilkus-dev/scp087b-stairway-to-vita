// world_ffp_lm.vert: world_ffp.vert plus a second texture stage that reads UV set 1
// (TEX_COORDS2, gxscene.cpp:136, 175). Only the 17 surfaces of endingScene.b3d use it (D-133).
//
// Attributes: position (3 floats), uv0 (2), uv1 (2). See world_ffp.vert for the rest.

uniform float4x4 mvp;
uniform float3 ambient;
uniform float4 brushColor;
uniform float3 uvU0;
uniform float3 uvV0;
uniform float3 uvU1; // texture matrix of stage 1
uniform float3 uvV1;

void main(
	float3 position,
	float2 uv0,
	float2 uv1,
	float4 out vcolor : COLOR,
	float3 out vuvz : TEXCOORD0,
	float2 out vuv1 : TEXCOORD1,
	float4 out clipPosition : POSITION
) {
	float4 clipPos = mul(float4(position, 1.0f), mvp);
	float3 st0 = float3(uv0, 1.0f);
	float3 st1 = float3(uv1, 1.0f);

	vcolor = float4(clamp(ambient * brushColor.rgb, 0.0f, 1.0f), brushColor.a);
	vuvz = float3(dot(st0, uvU0), dot(st0, uvV0), clipPos.w);
	vuv1 = float2(dot(st1, uvU1), dot(st1, uvV1));
	clipPosition = clipPos;
}
