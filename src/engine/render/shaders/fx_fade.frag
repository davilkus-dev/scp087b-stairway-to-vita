// fx_fade.frag: solid colour x alpha. fadeColor.a is the alpha; the blend state is the engine's.

uniform float4 fadeColor;

float4 main() {
	return fadeColor;
}
