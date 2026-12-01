uniform float offsetX;

void main(float2 position, float4 out clipPosition : POSITION) {
    clipPosition = float4(position.x + offsetX, position.y, 0.5f, 1.0f);
}
