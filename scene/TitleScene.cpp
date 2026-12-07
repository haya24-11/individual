#include <array>
#include "TitleScene.h"
#include "../system/renderer.h"
#include "../system/CShader.h"
#include "../system/meshmanager.h"
#include "../system/CDirectInput.h"
#include "../system/DebugUI.h"
#include "../system/scenemanager.h"
#include "../system/LoadingScreen.h"
#include "../system/imgui/imgui.h"

namespace
{
	constexpr float kFloorY = -100.0f;	// 地面の高さ（対戦画面と同じ）
}

void TitleScene::init()
{
	// カメラ。位置と注視点は毎 F FightingCamera が決める
	m_camera.Init();
	m_camera.SetPosition(Vector3(0, 0, -300));
	m_camera.SetLookat(Vector3(0, 0, 0));
	m_camera.SetUP(Vector3(0, 1, 0));

	// シェーダ。ほかのシーンが先に登録していればそれを使う（同じ名前で二重に作らない）
	if (!ShaderManager::Contains("Shader3D"))
	{
		auto s = std::make_unique<CShader>();
		s->Create("shader/vertexLightingVS.hlsl", "shader/vertexLightingPS.hlsl");
		ShaderManager::Register<CShader>("Shader3D", std::move(s));
	}
	if (!ShaderManager::Contains("Skin3D"))
	{
		auto s = std::make_unique<CShader>();
		s->Create("shader/vertexLightingOneSkinVS.hlsl", "shader/vertexLightingPS.hlsl");
		ShaderManager::Register<CShader>("Skin3D", std::move(s));
	}
	LoadingScreen::Progress(0.10f);

	// キャラ。対戦画面と同じ位置・向きに置き、構え（idleName）をループ再生する
	m_motionLib.Scan("assets/motion");

	m_p1.pos   = Vector3(-150, kFloorY, 0);	// 左側
	m_p1.faceY = -PI / 2.0f;				// 相手（+X方向）を向く
	m_p1.Init(&m_motionLib, "assets/motion/X Bot.fbx", "assets/motion/");
	LoadingScreen::Progress(0.55f);

	m_p2.pos   = Vector3(150, kFloorY, 0);	// 右側
	m_p2.faceY = PI / 2.0f;					// 相手（-X方向）を向く
	m_p2.Init(&m_motionLib, "assets/motion/X Bot.fbx", "assets/motion/");
	LoadingScreen::Progress(0.95f);

	// 床と壁（対戦画面と同じ大きさ・タイルの繰り返し）
	const float tile = 10.0f;
	std::array<Vector2, 4> flooruv = { Vector2(0, 0), Vector2(tile, 0), Vector2(0, tile), Vector2(tile, tile) };
	m_floor = std::make_unique<CSprite>(2000, 2000, "assets/texture/floortile.png", flooruv);
	std::array<Vector2, 4> walluv  = { Vector2(0, 0), Vector2(tile, 0), Vector2(0, tile * 0.5f), Vector2(tile, tile * 0.5f) };
	m_wall  = std::make_unique<CSprite>(2000, 1000, "assets/texture/floortile.png", walluv);

	// ツール窓。this を渡すので、このシーンが表示中のときだけ出る
	DebugUI::RedistDebugFunction([this]() { drawToolsUI(); }, this);
}

void TitleScene::update(uint64_t deltatime)
{
	const float dt = deltatime / 1'000'000.0f;	// マイクロ秒 → 秒

	// キャラは入力を受けず、構えのアニメーションを 1F 進めるだけ（Control を呼ばないので立ったまま）
	m_p1.Update();
	m_p2.Update();

	// カメラは対戦画面と同じく、2人の中点を正面から映す
	m_fightCam.Update(dt, m_camera, m_p1.pos, m_p2.pos);

	// Enter / Space で対戦画面へ（攻撃ボタンは使わない：押したまま対戦画面に入ると技が出てしまうため）
	// ImGui に文字を打っている間は反応しない
	CDirectInput& in = CDirectInput::GetInstance();
	if (!ImGui::GetIO().WantTextInput &&
		(in.CheckKeyBufferTrigger(DIK_RETURN) || in.CheckKeyBufferTrigger(DIK_SPACE)))
	{
		goToFight();
	}
	// M でモーション編集画面へ
	else if (!ImGui::GetIO().WantTextInput && in.CheckKeyBufferTrigger(DIK_M))
	{
		goToEditor();
	}
}

void TitleScene::draw(uint64_t deltatime)
{
	m_camera.Draw();	// view / projection を設定

	// キャラ
	m_p1.Draw();
	m_p2.Draw();

	// 床と壁。板ポリは裏から見ても消えないよう両面で描く
	ShaderManager::Get<CShader>("Shader3D")->SetGPU();
	Renderer::DisableCulling(false);
	m_floor->Draw(Vector3(1, 1, 1), Vector3(PI / 2.0f, 0, 0), Vector3(0, kFloorY, 0));	// X 軸 90° で水平に
	m_wall->Draw(Vector3(1, 1, 1), Vector3(0, 0, 0),
		Vector3(0, kFloorY + m_wall->GetHeight() * 0.5f, m_wallZ));						// 下端を地面に付ける
	Renderer::DisableCulling(true);
}

void TitleScene::dispose()
{
}

void TitleScene::drawToolsUI()
{
	ImGui::Begin("タイトル###Title Tools");
	if (ImGui::Button("対戦へ →##to fight")) goToFight();
	ImGui::SameLine();
	if (ImGui::Button("モーション編集へ →##to motion")) goToEditor();
	ImGui::TextDisabled("Enter / Space で対戦、M でモーション編集へ移ります");
	ImGui::End();
}

void TitleScene::goToFight()
{
	// 切り替えは SceneManager が次の Update の頭で行う。初めて開くときはロード画面が出る
	SceneManager::RequestScene("FightScene");
}

void TitleScene::goToEditor()
{
	// 切り替えは SceneManager が次の Update の頭で行う。初めて開くときはロード画面が出る
	SceneManager::RequestScene("MotionScene");
}
