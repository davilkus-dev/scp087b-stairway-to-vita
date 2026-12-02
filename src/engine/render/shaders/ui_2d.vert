// ui_2d.vert: 2D quads in screen pixels (DrawImage, loading and intro images, text glyph quads).
// Attributes: position (2 floats, pixels, origin top left, y down), uv0 (2 floats).
// screen = (2 / width, -2 / height, -1, 1) of the virtual 2D screen the caller draws in, so that
// ndc = position * screen.xy + screen.zw. Shared by ui_2d and ui_text.

uniform float4 screen;

void main(
	float2 position,
	float2 uv0,
	float2 out vuv : TEXCOORD0,
	float4 out clipPosition : POSITION
) {
	vuv = uv0;
	clipPosition = float4(position * screen.xy + screen.zw, 0.0f, 1.0f);
}
