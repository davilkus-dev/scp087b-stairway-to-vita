// ui_text.frag: glyphs of a baked font atlas (A8, coverage in .a). Vertex stage: ui_2d.vert.
//
// textEdge.x = 1 for the 1-bit Pretext font (plan section 8, D-131 item 4): the coverage is hardened with an
// alpha test GREATER than the reference, as Blitz's alpha test is (gxscene.cpp:45-46; the engine passes
// 128 / 255 = textEdge.y), then alpha-blended.
// textEdge.x = 0 for the antialiased HUD font (Liberation Mono, D-131 item 8): coverage as it is.
// DEVIATION(D-133): the alpha test is a blend factor of 0 or 1 instead of a discard, so the program has no
// discard (which would turn off early depth rejection); the 2D pass has no depth test, so the picture is the same.
// Blitz draws black text as RGB (0, 0, 16) (gxfont.cpp:34-36, D-131 item 7): a tint whose rgb is exactly
// zero becomes (0, 0, 16 / 255). Blend: SRCALPHA, INVSRCALPHA (engine state).

uniform sampler2D tex0 : TEXUNIT0;
uniform float4 tint;
uniform float2 textEdge;

float4 main(float2 vuv : TEXCOORD0) {
	float coverage = tex2D(tex0, vuv).a;
	float hard = (coverage > textEdge.y) ? 1.0f : 0.0f;
	coverage = lerp(coverage, hard, textEdge.x);
	float black = (tint.r + tint.g + tint.b == 0.0f) ? 1.0f : 0.0f;
	float3 rgb = tint.rgb + float3(0.0f, 0.0f, 16.0f / 255.0f) * black;
	return float4(rgb, tint.a * coverage);
}
