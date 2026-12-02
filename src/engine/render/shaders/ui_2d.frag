// ui_2d.frag: textured quad x colour. Opaque images (D-124: no colour key) use tint (1, 1, 1, 1); a
// fade of an image sets tint.a. The blend state is the engine's.

uniform sampler2D tex0 : TEXUNIT0;
uniform float4 tint;

float4 main(float2 vuv : TEXCOORD0) {
	return tex2D(tex0, vuv) * tint;
}
