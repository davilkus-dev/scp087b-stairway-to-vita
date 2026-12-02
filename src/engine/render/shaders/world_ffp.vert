// world_ffp.vert: vertex stage of the Blitz3D (Direct3D 7 fixed-function) world surface, one texture.
// Interface and equations: docs/DECISIONS.md D-133, tools/shader_baker/README.md.
// Dialect: the probe sources in tools/graphics_probe/ and third_party/vitaGL/source/shaders/ffp_v.h.
//
// Attributes (bound by name, index = order here): position (3 floats), uv0 (2 floats, UV set 0).
// mvp is projection * view * world, uploaded with glUniformMatrix4fv(..., GL_FALSE, column-major GL
// array) as in third_party/vitaGL/samples/skybox_env_map. Its clip w must be the eye-space depth (any
// perspective projection gives that), because the fog distance below is that depth.

uniform float4x4 mvp;
uniform float3 ambient;    // D3DRENDERSTATE_AMBIENT as 0..1 (gxscene.cpp:249-252: white for EntityFX 1)
uniform float4 brushColor; // brush colour rgb and alpha (rs.color, rs.alpha, gxscene.cpp:405-417)
uniform float3 uvU0;       // texture matrix of stage 0: u' = dot((u, v, 1), uvU0) (texture.cpp:169-180)
uniform float3 uvV0;       // v' = dot((u, v, 1), uvV0); identity is (1,0,0) and (0,1,0)

void main(
	float3 position,
	float2 uv0,
	float4 out vcolor : COLOR,
	float3 out vuvz : TEXCOORD0,
	float4 out clipPosition : POSITION
) {
	float4 clipPos = mul(float4(position, 1.0f), mvp);
	float3 st = float3(uv0, 1.0f);

	// D3D lighting with no lights enabled: colour = global ambient * material ambient (+ emissive 0),
	// clamped; alpha = material diffuse alpha. COLORVERTEX is off (no EntityFX 2, see D-133), so the
	// material is the brush colour (gxscene.cpp:36-41, 405-409, 455-457).
	vcolor = float4(clamp(ambient * brushColor.rgb, 0.0f, 1.0f), brushColor.a);

	// UV set 0 through the stage's texture matrix (D3DTTFF_COUNT2, gxscene.cpp:175-181), then the eye
	// depth W-fog needs (gxscene.cpp:63-65: FOGTABLEMODE LINEAR with W-fog).
	vuvz = float3(dot(st, uvU0), dot(st, uvV0), clipPos.w);
	clipPosition = clipPos;
}
