uniform sampler2D sourceTexture : TEXUNIT0;

float4 main(float2 uv : TEXCOORD0) {
    float4 pixel = tex2D(sourceTexture, uv);
    return float4(lerp(float3(0.04f, 0.04f, 0.04f), pixel.rgb, pixel.a), 1.0f);
}
