#include <algorithm>
#include <memory>
#include <windows.h>
#include "LoadingScreen.h"
#include "renderer.h"
#include "CSprite.h"
#include "../Application.h"

namespace
{
	// 座標はすべて元の画像（1672 × 941）の大きさで考え、最後に画面の大きさへ拡大・縮小する
	constexpr float kImgW = 1672.0f;
	constexpr float kImgH = 941.0f;

	// ---- パネル（「LOADING...」の文字と空のバー）を置く場所 ----
	// ここを変えれば、位置と大きさを調整できる
	constexpr float kPanelScale       = 0.6f;	// パネルの大きさ（元の画像のままなら 1.0）
	constexpr float kBarRightMargin   = 60.0f;	// バーの右端から画面の右端まで
	constexpr float kBarBottomMargin  = 55.0f;	// バーの下端から画面の下端まで

	// ---- パネル画像（1136 × 261）の中の位置。画像を作り直さない限り変えない ----
	constexpr float kPanelW    = 1136.0f;
	constexpr float kPanelH    = 261.0f;
	constexpr float kBarRight  = 1095.0f;	// バーの外枠の右端
	constexpr float kBarBottom = 216.0f;	// バーの外枠の下端
	constexpr float kFillLeft  = 59.0f;		// 中身の左端（真ん中の行で）
	constexpr float kFillY     = 194.0f;	// 中身の真ん中の行
	constexpr float kFillH     = 27.0f;		// 中身の高さ
	constexpr float kFillLen   = 1011.0f;	// 100% のときの長さ（真ん中の行で）
	constexpr float kFillSlant = 0.75f;		// 斜め：1 行上がるごとに右へずれる量

	std::unique_ptr<CSprite> g_bg;		// 背景（文字もバーも無い）
	std::unique_ptr<CSprite> g_panel;	// 文字と空のバー（端はなめらかに透明）
	std::unique_ptr<CSprite> g_fill;	// 中身（1 × 1 の板を、行列で大きさと斜めを付けて描く）
}

void LoadingScreen::Begin()
{
	if (!g_bg)
	{
		g_bg    = std::make_unique<CSprite>((int)kImgW, (int)kImgH, "assets/texture/loading/loading_bg.png");
		g_panel = std::make_unique<CSprite>((int)kPanelW, (int)kPanelH, "assets/texture/loading/loading_panel.png");
		g_fill  = std::make_unique<CSprite>(1, 1, "assets/texture/loading/loading_fill.png");
	}
	s_active = true;
	s_rate   = 0.0f;
	draw();
}

void LoadingScreen::Progress(float rate)
{
	if (!s_active) return;	// ロード画面を出していないとき（2 回目以降に init し直す場合など）は何もしない
	s_rate = std::clamp(rate, s_rate, 1.0f);	// 戻らないように（前より短い値は無視）
	draw();
}

void LoadingScreen::End()
{
	if (!s_active) return;
	s_rate = 1.0f;
	draw();
	s_active = false;
}

void LoadingScreen::draw()
{
	const float W = (float)Application::GetWidth();
	const float H = (float)Application::GetHeight();
	const Matrix4x4 toScreen = Matrix4x4::CreateScale(W / kImgW, H / kImgH, 1.0f);	// 元の画像 → 画面

	// パネルの左上（元の画像の座標）。バーの右端・下端が、画面の端から決めた距離になるように置く
	const float panelX = kImgW - kBarRightMargin  - kBarRight  * kPanelScale;
	const float panelY = kImgH - kBarBottomMargin - kBarBottom * kPanelScale;
	const Matrix4x4 toPanel = Matrix4x4::CreateScale(kPanelScale, kPanelScale, 1.0f)
		* Matrix4x4::CreateTranslation(panelX, panelY, 0.0f);	// パネルの中の座標 → 元の画像の座標

	Renderer::Begin();
	Renderer::SetDepthEnable(false);
	Renderer::SetBlendState(BS_ALPHABLEND);	// パネルの端を透かす

	// 背景：画面いっぱい（板の中心が原点なので、画像の中心へ動かしてから拡大する）
	g_bg->Draw(Matrix4x4::CreateTranslation(kImgW * 0.5f, kImgH * 0.5f, 0.0f) * toScreen);

	// パネル：文字と空のバー
	g_panel->Draw(Matrix4x4::CreateTranslation(kPanelW * 0.5f, kPanelH * 0.5f, 0.0f) * toPanel * toScreen);

	// 中身：伸ばした割合だけ UV で切り出す（縞が伸び縮みしないように）
	if (s_rate > 0.0f)
	{
		const Vector2 uv[4] = { Vector2(0.0f, 0.0f), Vector2(s_rate, 0.0f), Vector2(0.0f, 1.0f), Vector2(s_rate, 1.0f) };
		g_fill->ModifyUV(uv);

		const float len = kFillLen * s_rate;
		Matrix4x4 shear = Matrix4x4::Identity;
		shear._21 = -kFillSlant;	// x' = x - slant × y（画面は下が +y なので、上の辺ほど右へずれる）

		const Matrix4x4 m = Matrix4x4::CreateScale(len, kFillH, 1.0f)
			* shear
			* Matrix4x4::CreateTranslation(kFillLeft + len * 0.5f, kFillY, 0.0f)
			* toPanel
			* toScreen;
		g_fill->Draw(m);
	}

	Renderer::SetDepthEnable(true);
	Renderer::End();	// 画面に出す

	pumpMessages();
}

void LoadingScreen::pumpMessages()
{
	MSG msg;
	while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
	{
		if (msg.message == WM_QUIT)
		{
			PostQuitMessage((int)msg.wParam);	// 終了はゲームループに任せる（ロードが終わってから抜ける）
			break;
		}
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}
}
