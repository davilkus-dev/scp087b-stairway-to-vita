#pragma once

// The shaders that are compiled on the console (ur0:data/libshacccg.suprx, like Shader Baker): D-174, several taps in
// the fragment shader, and one lookup with explicit gradients. For the price of D-174 the game's own world_ffp source
// is taken and its one lookup replaced by a function; the hardware variants do not need any of this. Cg, same dialect
// as src/engine/render/shaders/.

namespace aniso_probe {

constexpr char kTapVertex[] = R"(
uniform float4x4 mvp;
void main(float3 position, float2 uv0, float2 out vuv : TEXCOORD0, float4 out clipPosition : POSITION) {
	vuv = uv0;
	clipPosition = mul(float4(position, 1.0f), mvp);
}
)";

constexpr char kGradientFragment[] = R"(
uniform sampler2D tex0 : TEXUNIT0;
uniform float4 tint;
float4 main(float2 vuv : TEXCOORD0) {
	return tex2D(tex0, vuv, ddx(vuv), ddy(vuv)) * tint;
}
)";

// The lookup in world_ffp.frag and what replaces it (tests/test_aniso_probe.py checks that the source still has it
// once).
constexpr char kGameLookup[] = "tex2D(tex0, vuvz.xy)";
constexpr char kTapLookup[] = "Taps(vuvz.xy)";

// Two taps, each covering half of the long axis; the level comes from the longer of (half the long axis, the short
// axis).
constexpr char kTwoTaps[] = R"(float4 Taps(float2 uv) {
	float2 dx = ddx(uv);
	float2 dy = ddy(uv);
	float swap = step(dot(dy, dy), dot(dx, dx));
	float2 major = lerp(dy, dx, swap);
	float2 minor = lerp(dx, dy, swap);
	float2 part = major * 0.5f;
	float2 offset = major * 0.25f;
	return (tex2D(tex0, uv - offset, minor, part) + tex2D(tex0, uv + offset, minor, part)) * 0.5f;
}

)";

constexpr char kFourTaps[] = R"(float4 Taps(float2 uv) {
	float2 dx = ddx(uv);
	float2 dy = ddy(uv);
	float swap = step(dot(dy, dy), dot(dx, dx));
	float2 major = lerp(dy, dx, swap);
	float2 minor = lerp(dx, dy, swap);
	float2 part = major * 0.25f;
	float2 inner = major * 0.125f;
	float2 outer = major * 0.375f;
	return (tex2D(tex0, uv - inner, minor, part) + tex2D(tex0, uv + inner, minor, part)
	        + tex2D(tex0, uv - outer, minor, part) + tex2D(tex0, uv + outer, minor, part)) * 0.25f;
}

)";

// Cheaper: ordinary lookups, the finer level from the texture's own bias of -1. Not right for surfaces seen head-on,
// which get the finer level too; it is here for its price.
constexpr char kTwoTapsCheap[] = R"(float4 Taps(float2 uv) {
	float2 dx = ddx(uv);
	float2 dy = ddy(uv);
	float2 offset = lerp(dy, dx, step(dot(dy, dy), dot(dx, dx))) * 0.25f;
	return (tex2D(tex0, uv - offset) + tex2D(tex0, uv + offset)) * 0.5f;
}

)";

} // namespace aniso_probe
