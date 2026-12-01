// 床に影を重ねる板ポリの頂点シェーダー。頂点はワールド座標でそのまま渡す
#include "common.hlsl"
#include "shadowCommon.hlsl"

SHADOW_PS_IN main(in SHADOW_VS_IN In)
{
    SHADOW_PS_IN Out;
    float4 wp = float4(In.Position, 1.0);

    Out.Position = mul(mul(wp, View), Projection);  // メインのカメラから見た位置
    Out.LightPos = mul(wp, LightViewProj);           // ライトから見た位置（シャドウマップと比べる）
    return Out;
}
