#include	"system/renderer.h"
#include    "system/DebugUI.h"
#include    "system/CDirectInput.h"
#include	"system/scenemanager.h"
#include	"fpscontrol.h"
#include	<algorithm>

void gameinit() 
{
	// レンダラの初期化    
	Renderer::Init();

	// DirectInputの初期化
	CDirectInput::GetInstance().Init(Application::GetHInstance(), 
		Application::GetWindow(),
		Application::GetWidth(),
		Application::GetHeight());

	// デバッグUIの初期化
	DebugUI::Init(Renderer::GetDevice(), Renderer::GetDeviceContext());

	// シーンマネージャの初期化
	SceneManager::Init();

	//　シーン選択
	SceneManager::SetCurrentScene("TitleScene");	// タイトルから始める（対戦画面へはタイトルから移る）

}

void gameupdate(uint64_t deltatime)
{
	CDirectInput::GetInstance().GetKeyBuffer();		// キーボードの状態を取得
	CDirectInput::GetInstance().GetMouseState();	// マウスの状態を取得

	// シーンマネージャの更新
	SceneManager::Update(deltatime);

}

void gamedraw(uint64_t deltatime) 
{
	// レンダリング前処理
	Renderer::Begin();

	// シーンマネージャの描画
	SceneManager::Draw(deltatime);

	// デバッグUIの描画
	DebugUI::Render();

	// レンダリング後処理
	Renderer::End();
}

void gamedispose() 
{
	// デバッグUIの終了処理
	DebugUI::DisposeUI();

	// シーンマネージャの終了処理
	SceneManager::Dispose();

	// レンダラの終了処理
	Renderer::Dispose();

}

// ゲームの進行は固定フレーム（1 回の更新 = ちょうど 1F = 1/60 秒）。描画は 1 周に 1 回。
// 経過時間をためておき、1/60 秒たまるごとに 1 回だけ更新する。
//   60Hz のモニター : 毎周ちょうど 1 回の更新
//   144Hz のモニター: 更新しない周が混ざるだけで、ゲームの速さは 60F/秒のまま
//   処理が重いとき  : 1 周で 2 回以上更新して追いつく（フレームが飛ばないので、判定の見逃しが起きない）
void gameloop()
{
	constexpr uint64_t kGameFps     = 60;							// ゲームの進行の速さ（F/秒）
	constexpr uint64_t kOneSecondUs = 1'000'000;
	constexpr uint64_t kFrameUs     = kOneSecondUs / kGameFps;		// 1F の長さ（マイクロ秒。更新に渡す値）
	constexpr uint64_t kMaxCatchUp  = 4;							// 1 周で追いつく最大フレーム数

	// フレームの待ち時間を計算する
	static FPS fpsrate(kGameFps);

	// たまった時間。マイクロ秒 × 60 の単位で持つ（1'000'000 / 60 の割り算の誤差がたまらないように）。
	// 最初の描画の前に必ず 1 回更新されるよう、1F 分ためた状態から始める
	static uint64_t accumulated = kOneSecondUs;

	// 前回実行されてからの経過時間を計算する
	const uint64_t delta_time = fpsrate.BeginFrame();

	// ブレークポイントなどで長く止まったあとに、何十回も更新して追いつこうとしないよう上限をつける
	accumulated += std::min(delta_time, kFrameUs * kMaxCatchUp) * kGameFps;

	// 1F 分たまるごとに 1 回更新する。更新には常に「1F の長さ」を渡す
	while (accumulated >= kOneSecondUs)
	{
		gameupdate(kFrameUs);
		accumulated -= kOneSecondUs;
	}

	// 描画は 1 周に 1 回（カメラなどの見た目用に、実際の経過時間を渡す）
	gamedraw(delta_time);

	// 規定時間までWAIT
	fpsrate.EndFrame();

}