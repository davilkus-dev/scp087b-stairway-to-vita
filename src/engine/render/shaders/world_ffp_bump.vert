// world_ffp_bump.vert: world_ffp.vert plus the relief of a normal map (OB-002, D-183): the brick walls only. The fixed-function
// part (colour, texture matrix, W-fog depth) is that of world_ffp; see there.
//
// Attributes: position (3 floats), uv0 (2 floats), tangent and bitangent (4 x u8 as 0..1, core/tangent_basis.h: the directions
// in mesh space in which u and v grow).
//
// The light is one point just above the camera, in world space: the game has no lights (ambient colour and black fog only), and
// the fog already darkens as if the player carried the light. The vector to it is given to the fragment stage in the surface's
// own axes (tangent, bitangent, normal); it is linear over a flat face, so the interpolation is exact.

uniform float4x4 mvp;
uniform float4x4 model; // world matrix of the model, uploaded like mvp
uniform float4 lightPos; // xyz: the light in world space; w: how far above the camera it is
uniform float3 ambient;
uniform float4 brushColor;
uniform float3 uvU0;
uniform float3 uvV0;
uniform float2 bumpUv; // the normal map is read at (u, v * bumpUv.x + bumpUv.y)

void main(
	float3 position,
	float2 uv0,
	float4 tangent,
	float4 bitangent,
	float4 out vcolor : COLOR,
	float3 out vuvz : TEXCOORD0,
	float2 out vbump : TEXCOORD1,
	float3 out vlight : TEXCOORD2,
	float4 out clipPosition : POSITION
) {
	float4 clipPos = mul(float4(position, 1.0f), mvp);
	float3 st = float3(uv0, 1.0f);
	float2 uv = float2(dot(st, uvU0), dot(st, uvV0));

	vcolor = float4(clamp(ambient * brushColor.rgb, 0.0f, 1.0f), brushColor.a);
	vuvz = float3(uv, clipPos.w);
	vbump = float2(uv.x, uv.y * bumpUv.x + bumpUv.y);

	// (v * 255 - 128) / 127: the byte encoding of core/tangent_basis.h. w = 0: a direction, not a point.
	float3 world = mul(float4(position, 1.0f), model).xyz;
	float3 axisU = normalize(mul(float4(tangent.xyz * (255.0f / 127.0f) - (128.0f / 127.0f), 0.0f), model).xyz);
	float3 axisV = normalize(mul(float4(bitangent.xyz * (255.0f / 127.0f) - (128.0f / 127.0f), 0.0f), model).xyz);
	float3 faceNormal = normalize(cross(axisU, axisV));
	// The normal is the side the camera sees (back faces are not drawn), whatever the UVs' handedness.
	float3 toCamera = lightPos.xyz - float3(0.0f, lightPos.w, 0.0f) - world;
	faceNormal *= dot(faceNormal, toCamera) < 0.0f ? -1.0f : 1.0f;

	float3 toLight = lightPos.xyz - world;
	vlight = float3(dot(toLight, axisU), dot(toLight, axisV), dot(toLight, faceNormal));
	clipPosition = clipPos;
}
