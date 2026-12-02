// fx_blur.frag: dreamfilter.bb feedback blur. The previous frame (history texture) is drawn over the
// frame with alpha = power: UpdateBlur sets EntityAlpha on a sprite with EntityFX 17 (full-bright and
// double-sided) and EntityBlend 1 (dreamfilter.bb:23, 27, 36). Full-bright gives a white vertex colour,
// the texture blend is MODULATE, so rgb is the history texel and alpha is power. The sprite belongs to
// a second camera whose fog mode stays FOG_NONE (camera.cpp:16), so there is no fog here.
// Blend: SRCALPHA, INVSRCALPHA (engine state). Vertex stage: fullscreen.vert.

uniform sampler2D tex0 : TEXUNIT0;
uniform float power;

float4 main(float2 vuv : TEXCOORD0) {
	return float4(tex2D(tex0, vuv).rgb, power);
}
