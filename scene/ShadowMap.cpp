#include "ShadowMap.h"
#include "../system/renderer.h"
#include "../system/dx11helper.h"
#include <cmath>

bool ShadowMap::Init(UINT size)
{
	m_size = size;
	ID3D11Device* dev = Renderer::GetDevice();

	// 深度テクスチャ。書くときは深度（D32）、読むときは R32 の色として使う
	D3D11_TEXTURE2D_DESC td{};
	td.Width = size; td.Height = size; td.MipLevels = 1; td.ArraySize = 1;
	td.Format = DXGI_FORMAT_R32_TYPELESS; td.SampleDesc.Count = 1;
	td.Usage = D3D11_USAGE_DEFAULT;
	td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	if (FAILED(dev->CreateTexture2D(&td, nullptr, m_tex.GetAddressOf()))) return false;

	D3D11_DEPTH_STENCIL_VIEW_DESC dd{};
	dd.Format = DXGI_FORMAT_D32_FLOAT;
	dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	if (FAILED(dev->CreateDepthStencilView(m_tex.Get(), &dd, m_dsv.GetAddressOf()))) return false;

	D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
	sd.Format = DXGI_FORMAT_R32_FLOAT;
	sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	sd.Texture2D.MipLevels = 1;
	if (FAILED(dev->CreateShaderResourceView(m_tex.Get(), &sd, m_srv.GetAddressOf()))) return false;

	// 比較サンプラー。範囲の外は深度 1（＝一番奥）として扱い、影にしない
	D3D11_SAMPLER_DESC smp{};
	smp.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	smp.AddressU = smp.AddressV = smp.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	smp.BorderColor[0] = smp.BorderColor[1] = smp.BorderColor[2] = smp.BorderColor[3] = 1.0f;
	smp.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
	smp.MaxLOD = D3D11_FLOAT32_MAX;
	if (FAILED(dev->CreateSamplerState(&smp, m_sampler.GetAddressOf()))) return false;

	// 定数バッファ（b8）
	D3D11_BUFFER_DESC cbd{};
	cbd.ByteWidth = sizeof(ShadowCB);
	cbd.Usage = D3D11_USAGE_DEFAULT;
	cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	if (FAILED(dev->CreateBuffer(&cbd, nullptr, m_cb.GetAddressOf()))) return false;

	// 床に重ねる板ポリ（毎回書き換えるので DYNAMIC）
	D3D11_BUFFER_DESC vbd{};
	vbd.ByteWidth = sizeof(Vector3) * 6;
	vbd.Usage = D3D11_USAGE_DYNAMIC;
	vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	if (FAILED(dev->CreateBuffer(&vbd, nullptr, m_vb.GetAddressOf()))) return false;

	// 影を重ねるシェーダー（頂点は位置だけ）
	D3D11_INPUT_ELEMENT_DESC layout[] = {
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};
	if (!CreateVertexShader(dev, "shader/shadowReceiveVS.hlsl", "main", "vs_5_0",
		layout, ARRAYSIZE(layout), m_vs.GetAddressOf(), m_layout.GetAddressOf())) return false;
	if (!CreatePixelShader(dev, "shader/shadowReceivePS.hlsl", "main", "ps_5_0", m_ps.GetAddressOf())) return false;

	return true;
}

void ShadowMap::updateConstants()
{
	ShadowCB cb{};
	cb.lightViewProj = m_lightViewProj.Transpose();	// 他の行列と同じく転置して送る
	cb.darkness = darkness;
	cb.bias     = bias;
	cb.texel    = (m_size > 0) ? 1.0f / (float)m_size : 0.0f;
	Renderer::GetDeviceContext()->UpdateSubresource(m_cb.Get(), 0, nullptr, &cb, 0, 0);
}

void ShadowMap::BeginCaster(const Vector3& focus, const Vector3& lightDir, float extent)
{
	if (!m_dsv) return;
	ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();

	// 元の描画先を控える（OMGetRenderTargets は参照を返すので EndCaster で Release）
	ctx->OMGetRenderTargets(1, &m_savedRTV, &m_savedDSV);
	UINT n = 1;
	ctx->RSGetViewports(&n, &m_savedVP);

	// 前のフレームで読み込み用に付けたままだと、深度として書けないので外す
	ID3D11ShaderResourceView* nullSRV = nullptr;
	ctx->PSSetShaderResources(1, 1, &nullSRV);

	// 深度だけを書く（色の描画先は無し）
	ctx->OMSetRenderTargets(0, nullptr, m_dsv.Get());
	ctx->ClearDepthStencilView(m_dsv.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
	D3D11_VIEWPORT vp{};
	vp.Width = (float)m_size; vp.Height = (float)m_size; vp.MaxDepth = 1.0f;
	ctx->RSSetViewports(1, &vp);
	Renderer::SetDepthEnable(true);

	// ライトのカメラ。平行光なので正射影で、focus を真ん中に撮る
	Vector3 dir = lightDir;
	if (dir.LengthSquared() < 1e-6f) dir = Vector3(0, -1, 0);
	dir.Normalize();
	const Vector3 eye = focus - dir * 2000.0f;
	const Vector3 up  = (fabsf(dir.y) > 0.99f) ? Vector3(0, 0, 1) : Vector3(0, 1, 0);

	Matrix4x4 view = DirectX::XMMatrixLookAtLH(eye, focus, up);
	Matrix4x4 proj = DirectX::XMMatrixOrthographicLH(extent, extent, 1.0f, 4000.0f);
	Renderer::SetViewMatrix(&view);
	Renderer::SetProjectionMatrix(&proj);
	m_lightViewProj = view * proj;
}

void ShadowMap::EndCaster()
{
	ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();
	ctx->OMSetRenderTargets(1, &m_savedRTV, m_savedDSV);
	ctx->RSSetViewports(1, &m_savedVP);
	if (m_savedRTV) { m_savedRTV->Release(); m_savedRTV = nullptr; }
	if (m_savedDSV) { m_savedDSV->Release(); m_savedDSV = nullptr; }
}

void ShadowMap::DrawGroundShadow(const Vector3& center, float floorY, float size)
{
	if (!m_vs || !m_ps || !m_srv) return;
	ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();

	// 床より少しだけ上に置く（床とまったく同じ高さだと、奥行きの比較でちらつく）
	const float y = floorY + 0.5f;
	const float h = size * 0.5f;
	const Vector3 a(center.x - h, y, center.z - h), b(center.x + h, y, center.z - h);
	const Vector3 c(center.x - h, y, center.z + h), d(center.x + h, y, center.z + h);
	const Vector3 verts[6] = { a, c, b, b, c, d };

	D3D11_MAPPED_SUBRESOURCE ms{};
	if (FAILED(ctx->Map(m_vb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) return;
	memcpy(ms.pData, verts, sizeof(verts));
	ctx->Unmap(m_vb.Get(), 0);

	updateConstants();

	// 今の設定を控えて、影用に差し替える
	D3D11_PRIMITIVE_TOPOLOGY oldTopo;
	ctx->IAGetPrimitiveTopology(&oldTopo);

	const UINT stride = sizeof(Vector3), offset = 0;
	ctx->IASetVertexBuffers(0, 1, m_vb.GetAddressOf(), &stride, &offset);
	ctx->IASetInputLayout(m_layout.Get());
	ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ctx->VSSetShader(m_vs.Get(), nullptr, 0);
	ctx->GSSetShader(nullptr, nullptr, 0);
	ctx->PSSetShader(m_ps.Get(), nullptr, 0);
	ctx->VSSetConstantBuffers(8, 1, m_cb.GetAddressOf());
	ctx->PSSetConstantBuffers(8, 1, m_cb.GetAddressOf());
	ctx->PSSetShaderResources(1, 1, m_srv.GetAddressOf());
	ctx->PSSetSamplers(1, 1, m_sampler.GetAddressOf());

	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::DisableCulling(false);	// 裏表を気にしない
	ctx->Draw(6, 0);
	Renderer::DisableCulling(true);

	// 次のフレームでシャドウマップに書けるよう、読み込み用の割り当てを外す
	ID3D11ShaderResourceView* nullSRV = nullptr;
	ctx->PSSetShaderResources(1, 1, &nullSRV);
	ctx->IASetPrimitiveTopology(oldTopo);
}
