void main(float2 position, float2 out uv : TEXCOORD0, float4 out clipPosition : POSITION) {
    uv = float2(position.x + 1.0f, 1.0f - position.y) * 0.5f;
    clipPosition = float4(position, 0.5f, 1.0f);
}
