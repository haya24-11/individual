// 床に影を重ねる板ポリのピクセルシェーダー。影の所だけ黒を半透明で重ねる
#include "shadowCommon.hlsl"

float4 main(in SHADOW_PS_IN In) : SV_Target
{
    float lit = ShadowLit(In.LightPos);
    return float4(0.0, 0.0, 0.0, ShadowDarkness * (1.0 - lit));
}
