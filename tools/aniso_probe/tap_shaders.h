#pragma once

// The probe's only shaders that are compiled on the console (ur0:data/libshacccg.suprx, like Shader Baker): the answer
// of D-174, several taps in the fragment shader, and the controls for it. The hardware variants do not need them: those
// run on the game's own baked programs. Same Cg dialect as src/engine/render/shaders/.

namespace aniso_probe {

constexpr char kTapVertex[] = R"(
uniform float4x4 mvp;
void main(float3 position, float2 uv0, float2 out vuv : TEXCOORD0, float4 out clipPosition : POSITION) {
	vuv = uv0;
	clipPosition = mul(float4(position, 1.0f), mvp);
}
)";

// One lookup with the gradients the unit would have found itself: the control, and the carrier for the hardware ratio
// on a lookup with explicit gradients.
constexpr char kGradientFragment[] = R"(
uniform sampler2D tex0 : TEXUNIT0;
uniform float4 tint;
float4 main(float2 vuv : TEXCOORD0) {
	return tex2D(tex0, vuv, ddx(vuv), ddy(vuv)) * tint;
}
)";

// Two taps, each covering half of the long axis; the level comes from the longer of (half the long axis, the short
// axis).
constexpr char kTwoTapFragment[] = R"(
uniform sampler2D tex0 : TEXUNIT0;
uniform float4 tint;
float4 main(float2 vuv : TEXCOORD0) {
	float2 dx = ddx(vuv);
	float2 dy = ddy(vuv);
	float swap = step(dot(dy, dy), dot(dx, dx));
	float2 major = lerp(dy, dx, swap);
	float2 minor = lerp(dx, dy, swap);
	float2 part = major * 0.5f;
	float2 offset = major * 0.25f;
	float4 sum = tex2D(tex0, vuv - offset, minor, part) + tex2D(tex0, vuv + offset, minor, part);
	return sum * 0.5f * tint;
}
)";

constexpr char kFourTapFragment[] = R"(
uniform sampler2D tex0 : TEXUNIT0;
uniform float4 tint;
float4 main(float2 vuv : TEXCOORD0) {
	float2 dx = ddx(vuv);
	float2 dy = ddy(vuv);
	float swap = step(dot(dy, dy), dot(dx, dx));
	float2 major = lerp(dy, dx, swap);
	float2 minor = lerp(dx, dy, swap);
	float2 part = major * 0.25f;
	float2 inner = major * 0.125f;
	float2 outer = major * 0.375f;
	float4 sum = tex2D(tex0, vuv - inner, minor, part) + tex2D(tex0, vuv + inner, minor, part)
	           + tex2D(tex0, vuv - outer, minor, part) + tex2D(tex0, vuv + outer, minor, part);
	return sum * 0.25f * tint;
}
)";

} // namespace aniso_probe
