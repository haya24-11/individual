#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include "../system/commontypes.h"

// キャラの影（シャドウマップ）。
//   1. BeginCaster〜EndCaster の間に、影を落とすもの（キャラ）を描く。
//      ライトの方向から見た深度だけがシャドウマップに書かれる
//   2. メインの描画の中で DrawGroundShadow を呼ぶと、床の上に影を半透明の黒で重ねる
// 使うレジスタ：定数バッファ b8 / テクスチャ t1 / サンプラー s1（shader/shadowCommon.hlsl）
class ShadowMap
{
public:
	bool Init(UINT size = 2048);

	// focus を中心に、一辺 extent の範囲をライトの方向（lightDir）から撮る。
	// view/proj をライトのものに変えるので、メインのカメラの Draw() より前に呼ぶこと
	void BeginCaster(const Vector3& focus, const Vector3& lightDir, float extent);
	void EndCaster();

	// Y = floorY の床（中心 center・一辺 size）に影を重ねる。メインのカメラの view/proj が設定済みであること
	void DrawGroundShadow(const Vector3& center, float floorY, float size);

	float darkness = 0.45f;		// 影の濃さ（0〜1）
	float bias     = 0.002f;	// 深度の比較に足す余裕

private:
	struct ShadowCB
	{
		Matrix4x4 lightViewProj;
		float darkness;
		float bias;
		float texel;
		float dummy;
	};

	UINT m_size = 0;
	Matrix4x4 m_lightViewProj{};

	Microsoft::WRL::ComPtr<ID3D11Texture2D>          m_tex;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView>   m_dsv;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
	Microsoft::WRL::ComPtr<ID3D11SamplerState>       m_sampler;
	Microsoft::WRL::ComPtr<ID3D11Buffer>             m_cb;
	Microsoft::WRL::ComPtr<ID3D11Buffer>             m_vb;		// 床に重ねる板ポリ（6 頂点）
	Microsoft::WRL::ComPtr<ID3D11VertexShader>       m_vs;
	Microsoft::WRL::ComPtr<ID3D11PixelShader>        m_ps;
	Microsoft::WRL::ComPtr<ID3D11InputLayout>        m_layout;

	// BeginCaster で控えた、元の描画先とビューポート
	ID3D11RenderTargetView* m_savedRTV = nullptr;
	ID3D11DepthStencilView* m_savedDSV = nullptr;
	D3D11_VIEWPORT          m_savedVP{};

	void updateConstants();
};
