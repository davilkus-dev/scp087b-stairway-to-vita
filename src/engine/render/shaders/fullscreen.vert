// fullscreen.vert: a screen-covering quad given in clip space for the history blur and the final pass.
// Attribute: position (2 floats, -1..1). uv = ((position * 0.5 + 0.5) * uvMap.xy) + uvMap.zw.
// uvMap (1, 1, 0, 0) reads a texture bottom-up (an OpenGL render target), (1, -1, 0, 1) top-down (an
// image). The engine chooses once render-to-texture is verified on the Vita (M3 step 3.5).

uniform float4 uvMap;

void main(
	float2 position,
	float2 out vuv : TEXCOORD0,
	float4 out clipPosition : POSITION
) {
	vuv = (position * 0.5f + 0.5f) * uvMap.xy + uvMap.zw;
	clipPosition = float4(position, 0.0f, 1.0f);
}
