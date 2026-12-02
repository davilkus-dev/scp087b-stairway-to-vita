// fx_fade.vert: a solid rectangle in screen pixels (fades, flashes, menu dim). Attribute: position
// (2 floats, pixels, origin top left). screen is the same uniform as in ui_2d.vert.

uniform float4 screen;

void main(
	float2 position,
	float4 out clipPosition : POSITION
) {
	clipPosition = float4(position * screen.xy + screen.zw, 0.0f, 1.0f);
}
