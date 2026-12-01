// 影（シャドウマップ）の共通部分。ShadowMap クラスが b8 / t1 / s1 に設定する

cbuffer ShadowBuffer : register(b8)
{
    matrix LightViewProj;   // ワールド → ライトから見たクリップ空間
    float  ShadowDarkness;  // 影の濃さ（0 = 影なし、1 = 真っ黒）
    float  ShadowBias;      // 深度の比較に足す余裕（影のちらつき防止）
    float  ShadowTexel;     // シャドウマップ 1 ピクセルぶんの UV（1 / 大きさ）
    float  ShadowDummy;     // PADDING
};

Texture2D              ShadowMapTex  : register(t1);
SamplerComparisonState ShadowSampler : register(s1);

struct SHADOW_VS_IN
{
    float3 Position : POSITION0;    // ワールド座標
};

struct SHADOW_PS_IN
{
    float4 Position : SV_POSITION;
    float4 LightPos : TEXCOORD0;    // ライトから見たクリップ座標
};

// 光が当たっている割合（1 = 当たっている、0 = 影）。周りの 3x3 を比べて縁をぼかす
float ShadowLit(float4 lightPos)
{
    float3 p  = lightPos.xyz / lightPos.w;
    float2 uv = float2(p.x * 0.5 + 0.5, -p.y * 0.5 + 0.5);

    // ライトの撮影範囲の外は影なし
    if (any(uv < 0.0) || any(uv > 1.0) || p.z > 1.0)
        return 1.0;

    float lit = 0.0;
    [unroll] for (int y = -1; y <= 1; ++y)
    {
        [unroll] for (int x = -1; x <= 1; ++x)
        {
            lit += ShadowMapTex.SampleCmpLevelZero(ShadowSampler, uv + float2(x, y) * ShadowTexel, p.z - ShadowBias);
        }
    }
    return lit / 9.0;
}
