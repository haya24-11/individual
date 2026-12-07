#include    <memory>
#include	<string>
#include	<array>
#include	<vector>
#include	<cstdint>
#include	<fstream>
#include	"FightScene.h"
#include	"../system/CShader.h"
#include	"../system/imgui/imgui.h"
#include	"../system/MeshManager.h"
#include	"../system/LoadingScreen.h"
#include	"../system/DebugUI.h"
#include	"../system/CStaticMesh.h"
#include	"../system/CStaticMeshRenderer.h"
#include	"../system/renderer.h"
#include	"../system/meshmanager.h"
#include	"../system/CDirectInput.h"
#include	"../system/LineDrawer.h"
#include	"../system/collision.h"
#include	<algorithm>
#include	<cmath>
#include	<filesystem>
#include	<string_view>
#include	"../CameraTake.h"
#include	"../CameraLibrary.h"
#include	"../system/scenemanager.h"
#include	"Hurtbox.h"

namespace {

	// 上・下・左・右 ／ 弱P(U)・強P(I)・弱K(J)・強K(K)
	const KeyBinding kP1Keys{ DIK_W, DIK_S, DIK_A, DIK_D, DIK_U, DIK_I, DIK_J, DIK_K };

	struct Load3DInfo {
		std::string filename;
		std::string texdirectoryname;
		Load3DInfo(std::string p1, std::string p2) {
			filename = p1;
			texdirectoryname = p2;
		}
	};

	// パスからファイル名だけを取り出す
	// ※ std::filesystem::path は narrow 文字列を cp932 として解釈するため、
	//    /utf-8 でビルドした UTF-8 リテラルを渡すと変換に失敗して例外(1113)になる。
	//    ここでは区切り文字で切るだけにして、文字コード変換を一切行わない。
	std::string getfilename(std::string_view filestring) {
		size_t pos = filestring.find_last_of("/\\");
		std::string_view name = (pos == std::string_view::npos)
			? filestring
			: filestring.substr(pos + 1);
		return std::string(name);
	}

	std::array<Load3DInfo, 15> g_loadmodel =
	{
			Load3DInfo(
				"assets/model/car000.x",			// モデル名
				"assets/model/"),					// テクスチャのパス

			Load3DInfo(
				"assets/model/car001.x",			// モデル名
				"assets/model/"),					// テクスチャのパス

			Load3DInfo(
				"assets/model/car002.x",			// モデル名
				"assets/model/"),					// テクスチャのパス

			Load3DInfo(
				"assets/model/f1.x",				// モデル名
				"assets/model/"),					// テクスチャのパス

			Load3DInfo(
				"assets/model/akai/akai.fbx",		// モデル名
				"assets/model/akai/"),				// テクスチャのパス

			Load3DInfo(
				"assets/model/Blue/Blue.pmx",		// モデル名
				"assets/model/Blue/"),				// テクスチャのパス

			Load3DInfo(
				"assets/model/glinco/glinco.pmx",	// モデル名
				"assets/model/glinco/"),			// テクスチャのパス

			Load3DInfo(
				"assets/model/hal/hal.pmx",			// モデル名
				"assets/model/hal/"),				// テクスチャのパス

			Load3DInfo(
				"assets/model/man/man.fbx",			// モデル名
				"assets/model/man/"),				// テクスチャのパス

			Load3DInfo(
				"assets/model/obj/goal.obj",		// モデル名
				"assets/model/obj/"),				// テクスチャのパス

			Load3DInfo(
				"assets/model/obj/cylinder.obj",	// モデル名
				"assets/model/obj/"),				// テクスチャのパス

			Load3DInfo(
				"assets/model/starwars/TIE_Fighter.x",				// モデル名
				"assets/model/starwars/texture/TIE-Fighter"),		// テクスチャのパス

			Load3DInfo(
				"assets/model/woman/woman.fbx",		// モデル名
				"assets/model/woman/"),				// テクスチャのパス

			Load3DInfo(
				"assets/model/jack1/JACK式ポプ子1.1.pmx",	// モデル名
				"assets/model/jack1/"),						// テクスチャのパス

			Load3DInfo(
				"assets/motion/X Bot.fbx",	// モデル名
				"assets/motion/")			// テクスチャのパス

			
	};

	// for debug
	void debugMeshinfo(std::string meshID) {

		CStaticMesh* smesh = MeshManager::getMesh<CStaticMesh>(meshID);
		const std::vector<VERTEX_3D>& vertices = smesh->GetVertices();
		const std::vector<uint32_t>& indices = smesh->GetIndices();
		const std::vector<SUBSET>& subsets = smesh->GetSubsets();

		{
			// テキストファイルとして開く
			std::ofstream ofs("vertices.txt");

			// 小数点以下6桁で出力
			ofs << std::fixed << std::setprecision(6);

			// ヘッダー
			ofs << "Index X Y Z\n";

			for (size_t i = 0; i < vertices.size(); ++i)
			{
				const Vector3& pos = vertices[i].Position;

				ofs << i << " "
					<< pos.x << " "
					<< pos.y << " "
					<< pos.z << "\n";
			}
		}

		{
			// テキストファイルとして開く
			std::ofstream ofs("indices.txt");

			// 小数点以下6桁で出力
			ofs << std::fixed << std::setprecision(6);

			// ヘッダー
			ofs << "Index \n";

			for (size_t i = 0; i < indices.size(); ++i)
			{
				const uint32_t& index = indices[i];

				ofs << i << " "
					<< index << "\n";
			}
		}

		// subsetの情報を出力
		{
			// テキストファイルとして開く
			std::ofstream ofs("subsets.txt");

			// 小数点以下6桁で出力
			ofs << std::fixed << std::setprecision(6);

			// ヘッダー
			ofs << "subset \n";

			for (size_t i = 0; i < subsets.size(); ++i)
			{
				const SUBSET& subset = subsets[i];

				ofs << i << " "
					<< subset.MaterialIdx << " "
					<< subset.IndexBase << "/"
					<< subset.IndexNum << ":"
					<< subset.VertexBase << "/"
					<< subset.VertexNum << ":"
					<< "\n";
			}
		}
	}
}

// モデルを未ロードならロード＋登録し、meshid（＝ファイル名）を返す
std::string FightScene::ensureModelLoaded(int index)
{
	std::string id = getfilename(g_loadmodel[index].filename);

	if (MeshManager::ContainsRenderer(id) == false)
	{
		// メッシュを生成
		std::unique_ptr<CStaticMesh> mesh = std::make_unique<CStaticMesh>();
		mesh->Load(g_loadmodel[index].filename, g_loadmodel[index].texdirectoryname);

		// メッシュレンダラを生成
		std::unique_ptr<CStaticMeshRenderer> meshrenderer = std::make_unique<CStaticMeshRenderer>();
		meshrenderer->Init(*mesh.get());

		MeshManager::RegisterMesh<CStaticMesh>(id, std::move(mesh));
		MeshManager::RegisterMeshRenderer<CStaticMeshRenderer>(id, std::move(meshrenderer));
	}

	return id;
}

// モデル選択（プレイヤーごとに使い回す）
void FightScene::debugModelSelect(const char* title, int& selectedIndex, std::string& meshId)
{
	// 同じウィンドウにP1/P2を並べるので、IDが衝突しないようスコープを分ける
	ImGui::PushID(title);
	ImGui::SeparatorText(title);

	// 現在選択されているモデルの名前をプレビュー用に取得（範囲外アクセスも防止）
	std::string preview_name = "なし";
	if (selectedIndex >= 0 && selectedIndex < g_loadmodel.size())
	{
		preview_name = getfilename(g_loadmodel[selectedIndex].filename);
	}

	// BeginComboを使ってドロップダウンを作成
	if (ImGui::BeginCombo("モデル##Model", preview_name.c_str()))
	{
		for (int i = 0; i < g_loadmodel.size(); ++i)
		{
			const bool is_selected = (selectedIndex == i);
			std::string item_name = getfilename(g_loadmodel[i].filename);

			// リストの各アイテムを描画し、クリックされたか判定
			if (ImGui::Selectable(item_name.c_str(), is_selected))
			{
				selectedIndex = i;
				meshId = ensureModelLoaded(i);
			}

			// ドロップダウンを開いた時、現在選択されているアイテムにフォーカスを合わせる
			if (is_selected)
			{
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}

	ImGui::Text("選択中のモデル番号: %d", selectedIndex);

	ImGui::PopID();
}

// 全機能を1つのウィンドウにまとめて描く（タブ＋折りたたみ）
void FightScene::drawMainToolsUI()
{
	ImGui::SetNextWindowSize(ImVec2(520, 720), ImGuiCond_FirstUseEver);
	ImGui::Begin("対戦 ツール###Main Tools");

	// ツールのウィンドウが画面からはみ出さないようにする。
	// 前回の位置（imgui.ini）が画面の端や外だと、タイトルバーが少し見えるだけで
	// 「消えた」ように見えるため、ウィンドウ全体をモニターの作業領域（タスクバーを除く）に収める。
	// マウスで動かしている最中に押し戻すと操作しにくいので、ボタンを離している間だけ行う
	{
		const ImGuiPlatformIO& pio = ImGui::GetPlatformIO();
		if (!pio.Monitors.empty() && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
		{
			const ImVec2 pos  = ImGui::GetWindowPos();
			const ImVec2 size = ImGui::GetWindowSize();

			// ウィンドウの中心が乗っているモニターに収める（どれにも乗っていなければメインモニター）
			const ImVec2 center(pos.x + size.x * 0.5f, pos.y + size.y * 0.5f);
			const ImGuiPlatformMonitor* mon = &pio.Monitors[0];
			for (const ImGuiPlatformMonitor& m : pio.Monitors)
			{
				if (center.x >= m.WorkPos.x && center.x < m.WorkPos.x + m.WorkSize.x &&
					center.y >= m.WorkPos.y && center.y < m.WorkPos.y + m.WorkSize.y)
				{
					mon = &m;
					break;
				}
			}

			// 画面より大きければ縮める
			const ImVec2 fit(std::min(size.x, mon->WorkSize.x), std::min(size.y, mon->WorkSize.y));
			if (fit.x != size.x || fit.y != size.y) ImGui::SetWindowSize(fit);

			// はみ出していれば内側へ押し戻す
			const ImVec2 np(
				std::clamp(pos.x, mon->WorkPos.x, mon->WorkPos.x + mon->WorkSize.x - fit.x),
				std::clamp(pos.y, mon->WorkPos.y, mon->WorkPos.y + mon->WorkSize.y - fit.y));
			if (np.x != pos.x || np.y != pos.y) ImGui::SetWindowPos(np);
		}
	}

	// モーション編集シーンへ（技・カメラワークの編集はすべてそちらで行う）。切り替えは次のフレームの頭で行われる
	if (ImGui::Button("モーション編集へ →##to motion")) SceneManager::RequestScene("MotionScene");

	if (ImGui::BeginTabBar("##MainTabs"))
	{
		// ---------------- カメラ ----------------
		if (ImGui::BeginTabItem("カメラ##Camera"))
		{
			int mode = (int)m_camMode;
			if (ImGui::RadioButton("対戦（基本）##Fighting (basic)", &mode, (int)CamMode::Fighting)) {
				m_camMode = CamMode::Fighting;
				m_splineCam.SetActive(false);
				m_fightCam.ResetSnap();
			}
			ImGui::SameLine();
			if (ImGui::RadioButton("スプライン（曲線）##Spline (curve)", &mode, (int)CamMode::Spline)) {
				m_camMode = CamMode::Spline;
				m_splineCam.Play();			// 先頭から
			}
			ImGui::Text("Cキー: 対戦カメラとスプラインカメラを切り替え");

			// 技カメラ
			ImGui::Separator();
			if (ImGui::Checkbox("技カメラ（技にひもづいたテイクを流す）##Move camera", &m_moveCamEnabled) && !m_moveCamEnabled)
				m_moveCam.Cancel();
			if (m_moveCam.IsActive())
				ImGui::Text("流し中: %s   %d F 目（%s）%s", m_moveCam.TakeKey().c_str(), m_moveCam.Frame(),
					CamPhaseName(m_moveCam.Sample().phase), m_moveCam.Mirrored() ? "  左右反転" : "");
			else
				ImGui::TextDisabled("技を出すと、技名と同じ技データ（MoveLibrary/<技名>.json）のカメラを流します");
			if (!m_moveCamStatus.empty()) ImGui::TextWrapped("%s", m_moveCamStatus.c_str());

			ImGui::Separator();
			ImGui::Checkbox("手動フリーカメラ（メイン画面）##Manual free-fly", &m_manualCam);

			if (ImGui::CollapsingHeader("カメラワーク再生##CameraWork Play", ImGuiTreeNodeFlags_DefaultOpen))
			{
				drawCameraWorkPlayUI();
			}

			if (ImGui::CollapsingHeader("対戦カメラのパラメータ##Fighting Params",
				ImGuiTreeNodeFlags_DefaultOpen))
			{
				m_fightCam.DrawUI();
			}

			if (ImGui::CollapsingHeader("被写界深度（DOF）##DOF", ImGuiTreeNodeFlags_DefaultOpen))
			{
				m_dof.DrawUI();
			}

			ImGui::EndTabItem();
		}

		// ---------------- モデル ----------------
		if (ImGui::BeginTabItem("モデル##Model"))
		{
			debugModelSelect("プレイヤー1 モデル###Player1 Model", m_p1Select, m_meshid);
			debugModelSelect("プレイヤー2 モデル###Player2 Model", m_p2Select, m_meshid2);
			drawMotionUI();
			ImGui::EndTabItem();
		}

		// ---------------- デバッグ ----------------
		if (ImGui::BeginTabItem("デバッグ##Debug"))
		{
			{
				const uint8_t b = m_p1Input.At().buttons;
				ImGui::Text("P1 入力: 方向 %d  弱P %s  強P %s  弱K %s  強K %s",
					m_p1Input.Dir(m_p1.Facing()),
					(b & BtnLP) ? "押" : "-", (b & BtnHP) ? "押" : "-",
					(b & BtnLK) ? "押" : "-", (b & BtnHK) ? "押" : "-");
			}
			ImGui::Text("66: %s   44: %s", m_dbgStepFwd > 0 ? "成立" : "-", m_dbgStepBack > 0 ? "成立" : "-");
			ImGui::Text("P1 状態: %s", Character::StateName(m_p1.State()));

			// 左右の入れ替え（左向きの技・技カメラの確認用）。立ち位置と向きを P1・P2 で入れ替える
			if (ImGui::Button("P1 と P2 の左右を入れ替える##Swap sides"))
			{
				const Vector3 p1Pos  = m_p1.pos;
				const float   p1Face = m_p1.faceY;
				m_p1.Warp(m_p2.pos);	// Warp：ワープした量を歩幅と勘違いしないように、ルートの差分も取り直す
				m_p1.faceY = m_p2.faceY;
				m_p2.Warp(p1Pos);
				m_p2.faceY = p1Face;
				m_fightCam.ResetSnap();
			}
			ImGui::SameLine();
			ImGui::TextDisabled("P1 は今 %s 向き", m_p1.Facing() > 0 ? "右" : "左");
			ImGui::Separator();


			ImGui::Checkbox("当たり判定を表示##Show hitbox", &m_showHitbox);
			ImGui::SliderFloat("線の濃さ##Hitbox alpha", &m_hitboxAlpha, 0.05f, 1.0f, "%.2f");
			ImGui::SliderFloat("塗りの濃さ##Hitbox fill alpha", &m_hitboxFillAlpha, 0.0f, 1.0f, "%.2f");
			ImGui::TextDisabled("緑＝やられ判定　青＝押し合い判定　（まだ判定は行っていません）");
			ImGui::Separator();
			ImGui::SliderFloat("壁の奥行き##Wall Z", &m_wallZ, 100.0f, 1000.0f, "%.0f");
			ImGui::Separator();
			ImGui::SliderFloat("ステージ端（中心から）##Stage half", &m_stageHalf, 200.0f, 1000.0f, "%.0f");
			ImGui::SliderFloat("画面端（2人の最大の間合い）##Max separation", &m_maxSeparation, 100.0f, 1200.0f, "%.0f");
			ImGui::Text("P1 x %.1f   P2 x %.1f   間合い %.1f", m_p1.pos.x, m_p2.pos.x, std::fabs(m_p2.pos.x - m_p1.pos.x));
			ImGui::TextDisabled("赤＝ステージ端（当たり判定の表示が ON のとき）");
			ImGui::Separator();

			// リムライト（キャラの輪郭光）。値を変えたらその場でシェーダーへ送り直す
			{
				RIMLIGHT rim = Renderer::GetRimLight();
				bool enable  = rim.Enable != FALSE;
				bool changed = false;
				changed |= ImGui::Checkbox("リムライト##Rim enable", &enable);
				changed |= ImGui::ColorEdit3("縁の色##Rim color", &rim.RimColor.x);
				changed |= ImGui::SliderFloat("縁の細さ##Rim power", &rim.Power, 0.5f, 8.0f, "%.1f");
				changed |= ImGui::SliderFloat("縁の明るさ##Rim intensity", &rim.Intensity, 0.0f, 3.0f, "%.2f");
				if (changed)
				{
					rim.Enable = enable ? TRUE : FALSE;
					Renderer::SetRimLight(rim);
				}
			}
			ImGui::Separator();
			ImGui::Checkbox("原点の座標軸を表示##Show axes", &m_showAxes);
			debugRubikCubeLocalRotation();
			ImGui::EndTabItem();
		}

		ImGui::EndTabBar();
	}

	ImGui::End();
}

// ローカル軸回転
void FightScene::debugRubikCubeLocalRotation()
{
	Vector3 inputangle = { 0.0f,0.0f,0.0f };

	ImGui::SliderFloat("X軸回転##X Rotation", &inputangle.x, 0.0f, PI);
	ImGui::SliderFloat("Y軸回転##Y Rotation", &inputangle.y, 0.0f, PI);
	ImGui::SliderFloat("Z軸回転##Z Rotation", &inputangle.z, 0.0f, PI);

	// ローカル軸を取得
	Vector3 up = m_RotationMtx.Up();
	Vector3 right = m_RotationMtx.Right();
	Vector3 forward = m_RotationMtx.Forward();

	Quaternion qy = Quaternion::CreateFromAxisAngle(up, inputangle.y);
	Quaternion qx = Quaternion::CreateFromAxisAngle(right, inputangle.x);
	Quaternion qz = Quaternion::CreateFromAxisAngle(forward, inputangle.z);

	m_RotationQ = m_RotationQ * qx * qy * qz;

	m_RotationMtx = Matrix4x4::CreateFromQuaternion(m_RotationQ);

	static Vector3 scale = { 1.0f,1.0f,1.0f };

	ImGui::SliderFloat("X軸拡大率##X scale", &scale.x, 0.5f, 20.0f);
	ImGui::SliderFloat("Y軸拡大率##Y scale", &scale.y, 0.5f, 20.0f);
	ImGui::SliderFloat("Z軸拡大率##Z scale", &scale.z, 0.5f, 20.0f);

	m_ScaleMtx = Matrix4x4::CreateScale(scale);
}

FightScene::FightScene()
{

}

void FightScene::update(uint64_t deltatime)
{
	// マイクロ秒 → 秒
	float dt = deltatime / 1'000'000.0f;

	CDirectInput& in = CDirectInput::GetInstance();

	// --- Player1 の入力を 1F 分ためる（段階2：表示で確かめるだけ） ---
	// 手動カメラ中と、ImGui に文字を打っている間は「入力なし」にする
	const bool blockInput = m_manualCam || ImGui::GetIO().WantTextInput;
	m_p1Input.Push(blockInput ? InputFrame{} : ReadKeyboard(kP1Keys));

	const int p1Facing = m_p1.Facing();
	m_dbgStepFwd  = m_p1Input.DoubleTap(6, p1Facing) ? 30 : std::max(m_dbgStepFwd - 1, 0);
	m_dbgStepBack = m_p1Input.DoubleTap(4, p1Facing) ? 30 : std::max(m_dbgStepBack - 1, 0);

	// --- Player1：入力から次の動きを決めて、1F 進める ---
	m_p1.Control(m_p1Input);
	m_p1.Update();

	// --- Player2（構えをループ再生するだけ） ---
	m_p2.Update();

	// --- 立ち位置：2人とも動き終わってから、画面端 → 押し合い → ステージ端 の順で直す ---
	resolveScreenEdge();	// 離れすぎない
	resolvePush();			// 重ならない
	resolveStageEdge();		// ステージの外へ出ない（端で押せなかった分は相手を下げる）
	m_prevX1 = m_p1.pos.x;	// 次の F に「離れる向きに動いた量」を求めるため
	m_prevX2 = m_p2.pos.x;

	// --- 技カメラ：P1 の技が始まった・終わったかを見る ---
	updateMoveCameraTrigger();

	// --- C キー: メインカメラを 基本 ⇔ スプライン でトグル ---
	if (in.CheckKeyBufferTrigger(DIK_C))
	{
		m_camMode = (m_camMode == CamMode::Spline) ? CamMode::Fighting : CamMode::Spline;

		// スプラインへ切り替えたときは必ず先頭から流す。
		// ループOFFだと終端で止まったままになり、切り替えても動かないため。
		if (m_camMode == CamMode::Spline) m_splineCam.Play();
		else {
			m_splineCam.SetActive(false);
			m_fightCam.ResetSnap();		// 復帰時は即スナップ
		}
	}

	// デバッグ第2ビューのカメラ操作はビュー窓のImGuiラムダ内で行う（別OSウィンドウでも効くように）

	// --- メインカメラを m_camera に反映する ---
	if (m_manualCam)
	{
		if (!m_prevManualCam)								// 手動ON開始時は現在姿勢を引き継ぐ
			m_manualFly.AdoptFromLookAt(m_camera.GetPosition(), m_camera.GetLookat());
		m_manualFly.Update(dt, m_camera);					// 手動フリー操作（WASD/右ドラッグ）

		// 手動カメラが優先。技カメラは F だけ進めて、画は書かない
		m_moveCam.Update(m_camera.GetPosition(), m_camera.GetLookat(), nullptr);
	}
	else
	{
		if (m_camMode == CamMode::Spline)
			m_splineCam.Update(dt, m_camera);					// 曲線カメラ
		else
			m_fightCam.Update(dt, m_camera, m_p1.pos, m_p2.pos);	// 格ゲー基本カメラ

		// 技カメラが流れていれば上書きする。対戦カメラは上で毎 F 計算しているので、
		// 戻り先（今の対戦カメラの画）が技の間に動いてもずれない
		m_moveCam.Update(m_camera.GetPosition(), m_camera.GetLookat(), &m_camera);
	}
	m_prevManualCam = m_manualCam;
}

// P1 の技の始まり・終わりを見て、技カメラを始める・止める。
// キャラの Update の後に呼ぶ（技の 1F 目は Frame() == 1）
void FightScene::updateMoveCameraTrigger()
{
	const CharState st = m_p1.State();
	const bool attacking = (st == CharState::Attack || st == CharState::CrouchAttack);

	if (attacking && m_p1.Frame() == 1)
	{
		// 新しい技の 1F 目。前の技のカメラがまだ技の途中なら、その技はここで終わり
		if (m_moveCam.MoveRunning()) m_moveCam.Stop();
		if (!m_moveCamEnabled) return;

		// 技名と同じ名前の技データにカメラがあれば流す（技データの無い技は何もしない）
		MoveData move;
		if (!MoveLibrary::Load(m_p1.CurrentName(), move)) return;

		std::string err;
		if (m_moveCam.Start(move, m_p1.pos, m_p1.Facing(), &err))
			m_moveCamStatus = "流しました: " + m_moveCam.TakeKey();
		else if (!err.empty())
			m_moveCamStatus = err;
		return;
	}

	// 技が終わった（構え・しゃがみなどへ戻った）
	if (!attacking && m_moveCam.MoveRunning()) m_moveCam.Stop();
}

void FightScene::draw(uint64_t deltatime)
{
	// オートフォーカス：2人の中間（胸の高さ）にピントを合わせる。
	// 深度バッファが持つのは「カメラの正面方向の奥行き」なので、直線距離ではなく視線方向の成分を使う
	if (m_dof.IsAutoFocus())
	{
		const Vector3 eye = m_camera.GetPosition();
		Vector3       fwd = m_camera.GetLookat() - eye;
		const Vector3 target = (m_p1.pos + m_p2.pos) * 0.5f + Vector3(0.0f, 120.0f, 0.0f);
		if (fwd.LengthSquared() > 1e-6f)
		{
			fwd.Normalize();
			m_dof.SetFocusDistance(std::max((target - eye).Dot(fwd), 1.0f));
		}
	}

	// メインパス。DOF が ON ならオフスクリーンに描いてから、ぼかして画面へ出す
	m_camera.Draw();
	m_dof.BeginScene();
	drawSceneGeometry();
	m_dof.EndScene();
}

// シーンの3D描画本体（view/projは呼び出し前に設定済み前提）
void FightScene::drawSceneGeometry()
{
	// 原点の座標軸（デバッグタブの「ローカル軸回転」で確かめるときだけ出す）
	if (m_showAxes)
	{
		// 3軸カラー
		Color axiscol[3] = {
			Color(1, 0, 0, 1),
			Color(0, 1, 0, 1),
			Color(0, 1, 1, 1)
		};

		// 3本のworld軸を描画
		for (int cnt = 0; cnt < m_segments.size(); cnt++)
		{
			Matrix4x4 worldmtx = Matrix4x4::Identity;
			m_segments[cnt]->SetWidth(3);
			m_segments[cnt]->Draw(worldmtx, Color(0, 0, 0, 1));
		}

		// 3本のローカル軸を描画
		for (int cnt = 0; cnt < m_segments.size(); cnt++)
		{
			m_segments[cnt]->SetWidth(3);
			m_segments[cnt]->Draw(m_RotationMtx, axiscol[cnt]);
		}
	}

	// player1 を描画（左・相手を向く）。X Bot ならスキンメッシュ、それ以外は静的モデル
	Matrix4x4 w1 = m_p1.World();

	if (m_p1.IsReady() && m_meshid == "X Bot.fbx")
	{
		m_p1.Draw();
	}
	else
	{
		// 静的モデル（X Bot 以外を選んだとき）は P2 と同じくデバッグの拡大率で描く
		w1 = m_ScaleMtx * Matrix4x4::CreateRotationY(m_p1.faceY) * Matrix4x4::CreateTranslation(m_p1.pos);
		Renderer::SetWorldMatrix(&w1);
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
		if (auto* r1 = MeshManager::getRenderer<CStaticMeshRenderer>(m_meshid)) r1->Draw();
	}
	
	Matrix4x4 w2 = m_p2.World();

	if (m_p2.IsReady() && m_meshid2 == "X Bot.fbx")
	{
		m_p2.Draw();
	}
	else
	{
		// 静的モデル（X Bot 以外を選んだとき）は従来どおりデバッグの拡大率で描く
		w2 = m_ScaleMtx * Matrix4x4::CreateRotationY(m_p2.faceY) * Matrix4x4::CreateTranslation(m_p2.pos);
		Renderer::SetWorldMatrix(&w2);
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
		if (auto* r2 = MeshManager::getRenderer<CStaticMeshRenderer>(m_meshid2)) r2->Draw();
	}

	
	// この先の可視化は静的シェーダ前提なので戻しておく
	ShaderManager::Get<CShader>("Shader3D")->SetGPU();


	// 板ポリ（草の地面）を描画（現在の3Dカメラのview/projを使用してワールド空間に配置）
	// 1枚ポリゴンはどちらの面からでも見えるようカリングを無効化（両面描画）してから描く
	if (m_sprite) {
		Renderer::DisableCulling(false);	// カリングOFF（両面）
		// X軸90度回転で水平化、モデル足元(y=-100)へ配置
		m_sprite->Draw(Vector3(1, 1, 1), Vector3(PI / 2.0f, 0, 0), Vector3(0, -100, 0));
		Renderer::DisableCulling(true);		// カリングON（通常）に戻す
	}

	// 奥の壁。板ポリはもともと縦向き（XY平面）なので回転なしで立つ。
	// 中心の高さを「地面 + 高さの半分」にして、下端を地面にぴったり付ける
	if (m_wall) {
		Renderer::DisableCulling(false);	// 裏側に回り込んでも見えるよう両面
		const float floorY = -100.0f;
		m_wall->Draw(Vector3(1, 1, 1), Vector3(0, 0, 0),
			Vector3(0, floorY + m_wall->GetHeight() * 0.5f, m_wallZ));
		Renderer::DisableCulling(true);
	}

	// 当たり判定の可視化（デバッグタブで ON にしたときだけ）
	// 枠線だけ・深度テスト無しで最後に描くことで、常に全部が手前に出る
	if (m_showHitbox)
	{
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
		Renderer::SetDepthEnable(false);				// 奥行きを無視して手前に重ねる
		Renderer::SetBlendState(BS_ALPHABLEND);			// 塗りを半透明にする

		// 1回目：中を半透明で塗る。2回目：同じ箱の枠線を上に重ねる
		const auto drawAll = [&](float alpha)
		{
			const Color green(0.1f, 1.0f, 0.1f, alpha);	// やられ判定
			const Color blue (0.2f, 0.4f, 1.0f, alpha);	// 押し合い判定

			drawHurtboxes(m_p1.Mesh(), w1, m_p1.scale, green);
			drawPushbox  (m_p1.Mesh(), w1, m_p1.scale, m_p1.PushHalf(), blue);
			drawHurtboxes(m_p2.Mesh(), w2, m_p2.scale, green);
			drawPushbox  (m_p2.Mesh(), w2, m_p2.scale, m_p2.PushHalf(), blue);

			// ステージ端（赤い細い板）。押し合いの箱の外側がここで止まる
			const Color red(1.0f, 0.2f, 0.2f, alpha);
			const float floorY = -100.0f;
			for (float x : { -m_stageHalf, m_stageHalf })
				drawBoneBox(Vector3(x, floorY, 0.0f), Vector3(x, floorY + 300.0f, 0.0f), 2.0f, 0.0f, red);
		};

		Renderer::SetFillMode(D3D11_FILL_SOLID);		// 中を塗る
		drawAll(m_hitboxFillAlpha);
		Renderer::SetFillMode(D3D11_FILL_WIREFRAME);	// 枠線
		drawAll(m_hitboxAlpha);

		Renderer::SetFillMode(D3D11_FILL_SOLID);		// 通常の塗りに戻す
		Renderer::SetDepthEnable(true);					// 深度テストを戻す
	}
}


void FightScene::init()
{
	refreshLibraryLists();		// ライブラリの一覧を読み込む

	// カメラ(3D)の初期化
	m_camera.Init();
	m_camera.SetPosition(Vector3(0, 0, -300));
	m_camera.SetLookat(Vector3(0, 0, 0));
	m_camera.SetUP(Vector3(0, 1, 0));

	//被写界深度
	m_dof.Init((UINT)Application::GetWidth(), (UINT)Application::GetHeight());


	// ローカル軸表示用線分の初期化
	m_segments[0] = std::make_unique<Segment>(Vector3(0, 0, 0), Vector3(100, 0, 0));
	m_segments[1] = std::make_unique<Segment>(Vector3(0, 0, 0), Vector3(0, 100, 0));
	m_segments[2] = std::make_unique<Segment>(Vector3(0, 0, 0), Vector3(0, 0, 100));

	// クオータニオンに単位クオータニオンをセット
	m_RotationQ = Quaternion::Identity;

	// シェーダを生成
	std::unique_ptr<CShader> shader{};
	shader = std::make_unique<CShader>();
	shader->Create(
		"shader/vertexLightingVS.hlsl",			// 頂点シェーダー
		"shader/vertexLightingPS.hlsl"			// ピクセルシェーダー
	);
	ShaderManager::Register<CShader>("Shader3D", std::move(shader));

	// ロード画面のバー。数字は、各区切りまでにかかる時間の割合（Debug ビルドで測った値。全体 約 8 秒）
	LoadingScreen::Progress(0.04f);

	// player1 / player2 の初期モデルを読み込み
	m_meshid  = ensureModelLoaded(m_p1Select);
	m_meshid2 = ensureModelLoaded(m_p2Select);
	LoadingScreen::Progress(0.32f);

	// --- Player1 アニメーション（アッパーカット試作） ---

	// スキニング用シェーダ（PSは静的と共通）
	std::unique_ptr<CShader> skinShader = std::make_unique<CShader>();
	skinShader->Create(
		"shader/vertexLightingOneSkinVS.hlsl",	// スキニング頂点シェーダー
		"shader/vertexLightingPS.hlsl"			// ピクセルシェーダー（静的と共通）
	);
	ShaderManager::Register<CShader>("Skin3D", std::move(skinShader));

	// モーション一覧を取得（各 FBX の読み込みは使うときまで遅らせる）
	m_motionLib.Scan("assets/motion");
	LoadingScreen::Progress(0.41f);

	// プレイヤー1
	m_p1.pos   = Vector3(-150, -100, 0);	// 左側・地面 Y=-100
	m_p1.faceY = -PI / 2.0f;				// 相手（+X方向）を向く
	m_p1.Init(&m_motionLib, "assets/motion/X Bot.fbx", "assets/motion/");
	LoadingScreen::Progress(0.70f);

	m_p2.pos = Vector3(150, -100, 0);	// 右側・地面 Y=-100
	m_p2.faceY = PI / 2.0f;				// 相手（-X方向）を向く
	m_p2.Init(&m_motionLib, "assets/motion/X Bot.fbx", "assets/motion/");
	LoadingScreen::Progress(0.97f);

	// 板ポリ（床タイルの地面）を生成：大きめサイズ＋UVを繰り返してタイリング
	const float tile = 10.0f;	// タイルを10×10回繰り返す
	std::array<Vector2, 4> grounduv = {
		Vector2(0, 0), Vector2(tile, 0), Vector2(0, tile), Vector2(tile, tile)
	};
	m_sprite = std::make_unique<CSprite>(2000, 2000, "assets/texture/floortile.png", grounduv);

	// 奥の壁：地面と同じテクスチャ。タイル1枚の大きさを地面と揃える（2000/10 = 200 単位）
	// 横2000・高さ1000 なので、横10枚・縦5枚
	std::array<Vector2, 4> walluv = {
		Vector2(0, 0), Vector2(tile, 0), Vector2(0, tile * 0.5f), Vector2(tile, tile * 0.5f)
	};
	m_wall = std::make_unique<CSprite>(2000, 1000, "assets/texture/floortile.png", walluv);


	// スプラインカメラ（再生専用）：既定の制御点・マーカーを生成。テイクを読み込むと置き換わる
	m_splineCam.Init();
	m_moveCam.Init();	// 技カメラ（技にひもづいたテイクを流す）

	// 全機能を1つのウィンドウにまとめて登録する（タブ＋折りたたみ）
	// this を渡すと、このシーンが表示中のときだけ描かれる（モーション編集シーンへ移ると隠れる）
	DebugUI::RedistDebugFunction([this]() {
		drawMainToolsUI();
		}, this);

	// 当たり判定の可視化用。サイズは描画のたびに設定するので初期値は仮
	m_hitBox = std::make_unique<Box>(10.0f, 10.0f, 10.0f);


}

void FightScene::dispose()
{

}

// ボーン2点を囲む長方形を1つ描く。2D格闘ゲームと同じく、判定は戦う平面（XY）だけで考える。
// 奥行き方向の位置と厚みは捨てて planeZ 上に平らに置くので、カメラを回しても形が変わらない。
void FightScene::drawBoneBox(const Vector3& a, const Vector3& b, float pad, float planeZ, const Color& col)
{
	if (!m_hitBox) return;

	// 板として見えるだけの最低限の厚み。判定には使わない
	constexpr float planeHalfZ = 1.0f;

	const Vector3 p(pad, pad, 0.0f);
	const Vector3 mn = Vector3::Min(a, b) - p;
	const Vector3 mx = Vector3::Max(a, b) + p;

	m_hitBox->SetSize(mx.x - mn.x, mx.y - mn.y, planeHalfZ * 2.0f);
	m_hitBox->Draw(Matrix4x4::CreateTranslation(
		Vector3((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f, planeZ)), col);
}

// やられ判定（段階3：形の確認用。当たり判定はまだ行わない）
void FightScene::drawHurtboxes(const CAnimationMeshBlender* mesh,
	const Matrix4x4& world, float scale, const Color& col)
{
	if (!mesh || !m_hitBox) return;

	// 体幹・頭・両腕・両脚を覆う箱。形はモーション編集で変えられる（HurtboxConfig.json）
	const float planeZ = world.Translation().z;	// このキャラが戦っている平面
	const float facing = Hurtbox::FacingOf(world);	// 向きで「前方へのずれ」の向きが変わる

	for (const HurtboxDef& d : Hurtbox::Defs())
	{
		Vector3 a, b;
		if (!mesh->GetBonePosition(d.from, a)) continue;
		if (!mesh->GetBonePosition(d.to,   b)) continue;

		// モデル空間 → ワールド（描画と同じ行列を通す）
		const HurtRect r = Hurtbox::Compute(d, Vector3::Transform(a, world), Vector3::Transform(b, world), scale, facing);

		m_hitBox->SetSize(std::max(r.w(), 0.1f), std::max(r.h(), 0.1f), 2.0f);	// 厚みは板として見えるだけ
		m_hitBox->Draw(Matrix4x4::CreateTranslation(Vector3(r.cx(), r.cy(), planeZ)), col);
	}
}

// 押し合い判定。2人とも同じ平面に立っているので、X 方向だけで考える。
// 重なった量を半分ずつ外側へ押し戻す（歩いて押すと、相手も同じ速さで下がる）。
// ルートモーションは腰の骨の前 F との差分で動かしていて pos を見ていないので、pos.x を直接書き換えてよい
void FightScene::resolvePush()
{
	const float minDist = m_p1.PushHalf() + m_p2.PushHalf();	// これより近づくと重なっている
	const float dx      = m_p2.pos.x - m_p1.pos.x;
	const float overlap = minDist - std::fabs(dx);
	if (overlap <= 0.0f) return;

	// P2 が P1 のどちら側にいるか。完全に同じ位置なら、P1 の向きの前に P2 がいることにする
	const float side = (dx != 0.0f) ? (dx > 0.0f ? 1.0f : -1.0f) : (float)m_p1.Facing();

	m_p1.pos.x -= side * overlap * 0.5f;
	m_p2.pos.x += side * overlap * 0.5f;
}

// 画面端。2人が m_maxSeparation より離れたら、はみ出した分だけ近づける。
// 戻すのは「この F に相手から離れる向きへ動いた側」。両方離れたら動いた量の割合で分ける
// （下がっている側だけが止まり、立っている相手が引っぱられないように）
void FightScene::resolveScreenEdge()
{
	const float dx     = m_p2.pos.x - m_p1.pos.x;
	const float excess = std::fabs(dx) - m_maxSeparation;
	if (excess <= 0.0f) return;

	const float side = (dx > 0.0f) ? 1.0f : -1.0f;	// P2 が P1 のどちら側にいるか

	// この F に相手から離れる向きへ動いた量（近づいた・動いていないなら 0）
	const float out1 = std::max(-(m_p1.pos.x - m_prevX1) * side, 0.0f);
	const float out2 = std::max( (m_p2.pos.x - m_prevX2) * side, 0.0f);
	const float total = out1 + out2;
	const float r1 = (total > 0.0f) ? out1 / total : 0.5f;	// P1 が受け持つ割合

	m_p1.pos.x += side * excess * r1;
	m_p2.pos.x -= side * excess * (1.0f - r1);
}

// ステージ端。押し合いの箱の外側が ±m_stageHalf を越えないように止める。
// 端の相手を押すと、押し合いで半分ずつ動かしたうち相手の分が端で止められて、また重なる。
// その重なりは端にいない側（押している側）を全部下げて消す
void FightScene::resolveStageEdge()
{
	const float h1 = m_p1.PushHalf();
	const float h2 = m_p2.PushHalf();
	const auto clamp1 = [&](float x) { return std::clamp(x, -m_stageHalf + h1, m_stageHalf - h1); };
	const auto clamp2 = [&](float x) { return std::clamp(x, -m_stageHalf + h2, m_stageHalf - h2); };

	const float x1 = clamp1(m_p1.pos.x);
	const float x2 = clamp2(m_p2.pos.x);
	const bool  wall1 = (x1 != m_p1.pos.x);		// 端で止めた
	const bool  wall2 = (x2 != m_p2.pos.x);
	m_p1.pos.x = x1;
	m_p2.pos.x = x2;
	if (!wall1 && !wall2) return;

	// 端で止めたせいで重なりが戻っていたら、端にいない側を下げる
	const float dx      = x2 - x1;
	const float overlap = (h1 + h2) - std::fabs(dx);
	if (overlap <= 0.0f) return;

	const float side = (dx != 0.0f) ? (dx > 0.0f ? 1.0f : -1.0f) : (float)m_p1.Facing();
	if (wall2) m_p1.pos.x = clamp1(x1 - side * overlap);	// P2 が端：P1 を下げる
	else       m_p2.pos.x = clamp2(x2 + side * overlap);	// P1 が端：P2 を下げる
}

// 押し合い判定。キャラの足元を基準にした縦長の箱を1個だけ置く。
// やられ判定と違ってアニメに追従させない（技を出すたびに押し合いが変わると挙動が不安定になるため）
void FightScene::drawPushbox(const CAnimationMeshBlender* mesh,
	const Matrix4x4& world, float scale, float halfWidth, const Color& col)
{
	if (!mesh) return;

	Vector3 head;
	if (!mesh->GetBonePosition("mixamorig:Head", head)) return;
	head = Vector3::Transform(head, world);

	const Vector3 base = world.Translation();	// 原点が足元なのでそのまま地面の高さ
	const float   half = halfWidth;				// 横幅の半分（判定と同じ値）
	const float   top  = base.y + (head.y - base.y) + 14.0f * scale;

	drawBoneBox(Vector3(base.x, base.y, base.z), Vector3(base.x, top, base.z),
		half, base.z, col);
}



// 「モデル」タブ内：Player1 のモーション選択（Begin/End は呼ばない）
void FightScene::drawMotionUI()
{
	ImGui::SeparatorText("プレイヤー1 モーション###P1 Motion");

	const auto& list = m_motionLib.List();
	if (list.empty())
	{
		ImGui::TextDisabled("assets/motion に FBX がありません");
		return;
	}
	m_motionSelect = std::clamp(m_motionSelect, 0, (int)list.size() - 1);

	// 一覧から選ぶ（未ロードのものは印を付ける）
	if (ImGui::BeginCombo("モーション##motion", list[m_motionSelect].name.c_str()))
	{
		for (int i = 0; i < (int)list.size(); ++i)
		{
			const bool loaded = m_motionLib.IsLoaded(list[i].name);
			std::string label = list[i].name + (loaded ? "" : "  (未読込)");
			if (ImGui::Selectable(label.c_str(), i == m_motionSelect)) m_motionSelect = i;
			if (i == m_motionSelect) ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}
	const std::string selName = list[m_motionSelect].name;

	ImGui::Checkbox("ループ##motion loop", &m_motionSelectLoop);
	ImGui::SameLine();
	if (ImGui::Button("再生##play motion")) m_p1.Play(selName, m_motionSelectLoop);

	// 選んだモーションを役割に割り当てる
	if (ImGui::Button("構えに設定##set idle")) { m_p1.idleName = selName; m_p1.Play(selName, true); }
	ImGui::SameLine();
	if (ImGui::Button("構えへ戻す##back to idle")) m_p1.Play(m_p1.idleName, true);

	// 技の割り当て：立ち/しゃがみ × 弱P・強P・弱K・強K の 8 枠から選んで、今のモーションを入れる
	static const char* kSlotNames[] = {
		"立ち 弱P (U)", "立ち 強P (I)", "立ち 弱K (J)", "立ち 強K (K)",
		"しゃがみ 弱P (2+U)", "しゃがみ 強P (2+I)", "しゃがみ 弱K (2+J)", "しゃがみ 強K (2+K)" };
	ImGui::SetNextItemWidth(170.0f);
	ImGui::Combo("##attack slot", &m_attackSlot, kSlotNames, IM_ARRAYSIZE(kSlotNames));
	ImGui::SameLine();
	if (ImGui::Button("技に設定##set attack"))
	{
		std::string& dst = (m_attackSlot < AtkCount)
			? m_p1.motions.standAttack[m_attackSlot]
			: m_p1.motions.crouchAttack[m_attackSlot - AtkCount];
		dst = selName;
	}

	// 移動系のモーションを1回だけ再生する（ルートモーションで位置が進むか確かめる）
	ImGui::SeparatorText("移動の確認###Move check");
	if (ImGui::Button("前ステップ##step fwd"))      m_p1.Play("Forward Step", false);
	ImGui::SameLine();
	if (ImGui::Button("バックステップ##step back")) m_p1.Play("Back Step", false);
	if (ImGui::Button("垂直ジャンプ##jump v"))      m_p1.Play("Vertical Jump", false);
	ImGui::SameLine();
	if (ImGui::Button("前ジャンプ##jump f"))        m_p1.Play("Forward Jump", false);
	ImGui::SameLine();
	if (ImGui::Button("後ろジャンプ##jump b"))      m_p1.Play("Back Jump", false);

	// 歩きの速さ（cm / F）。歩きはアニメに関係なくこの速さで動く
	ImGui::SetNextItemWidth(110.0f);
	ImGui::DragFloat("前歩き (cm/F)##walk fwd speed", &m_p1.walkFwdSpeed, 0.01f, 0.0f, 5.0f, "%.2f");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(110.0f);
	ImGui::DragFloat("後ろ歩き (cm/F)##walk back speed", &m_p1.walkBackSpeed, 0.01f, 0.0f, 5.0f, "%.2f");

	ImGui::Checkbox("アニメの歩幅で移動する（ステップ・ジャンプ）##apply root motion", &m_p1.applyRootMotion);
	ImGui::SameLine();
	if (ImGui::Button("位置を戻す##reset pos")) m_p1.Warp(Vector3(-150, -100, 0));
	ImGui::Text("プレイヤー1 の位置: (%.0f, %.0f, %.0f)", m_p1.pos.x, m_p1.pos.y, m_p1.pos.z);

	ImGui::Text("構え: %s", m_p1.idleName.c_str());
	static const char* kBtnNames[AtkCount] = { "弱P", "強P", "弱K", "強K" };
	for (int i = 0; i < AtkCount; ++i)
		ImGui::Text("%s: 立ち %s / しゃがみ %s", kBtnNames[i],
			m_p1.motions.standAttack[i].c_str(), m_p1.motions.crouchAttack[i].c_str());
	ImGui::Text("再生中: %s  キー %d / 全%d  %s",
		m_p1.CurrentName().c_str(), m_p1.Key(), m_p1.Keys(),
		m_p1.IsLooping() ? "(ループ)" : "(1回)");
}

// フォルダを走査して一覧のキャッシュを更新する。
// 毎フレーム走査すると無駄なので、選択が変わった時とボタンを押した時だけ呼ぶ。
void FightScene::refreshLibraryLists()
{
	m_libChars = CameraLibrary::Characters();
	m_libMoves = CameraLibrary::Moves(m_libChar);
	m_libTakes = CameraLibrary::Takes(m_libChar, m_libMove);
}

bool FightScene::applyModelByName(const std::string& fileName, int& selectIndex, std::string& meshId)
{
	if (fileName.empty()) return false;

	for (int i = 0; i < (int)g_loadmodel.size(); ++i)
	{
		if (getfilename(g_loadmodel[i].filename) != fileName) continue;

		selectIndex = i;
		meshId = ensureModelLoaded(i);
		return true;
	}
	return false;	// カタログから消えたモデル。呼び出し側で警告を出す
}


// 「カメラタブ」の中の、カメラワーク再生。Begin/End は呼ばない。
// テイクの作成・編集・保存はモーション編集シーンで行う。ここでは選んで読み込み、C キーで再生するだけ
void FightScene::drawCameraWorkPlayUI()
{
	// 選んだテキストをバッファへ書き戻す小道具
	auto pickInto = [](const char* id, char* buf, size_t size,
		const std::vector<std::string>& list) -> bool
		{
			bool changed = false;
			if (ImGui::BeginCombo(id, buf))
			{
				for (const std::string& s : list)
				{
					if (ImGui::Selectable(s.c_str(), s == buf))
					{
						std::snprintf(buf, size, "%s", s.c_str());
						changed = true;
					}
				}
				ImGui::EndCombo();
			}
			return changed;
		};

	bool dirty = false;
	dirty |= pickInto("キャラ##Play character", m_libChar, sizeof(m_libChar), m_libChars);
	dirty |= pickInto("技##Play move", m_libMove, sizeof(m_libMove), m_libMoves);
	if (dirty) refreshLibraryLists();	// キャラや技が変わったら、下位の一覧を追従させる
	pickInto("テイク##Play take", m_libTake, sizeof(m_libTake), m_libTakes);

	if (ImGui::Button("読み込んで再生##Load take"))
	{
		CameraTake take;
		std::string err;

		if (!CameraLibrary::Load(m_libChar, m_libMove, m_libTake, take, &err))
		{
			m_libStatus = "読み込めません: " + err;
		}
		else if (!m_splineCam.RestoreFrom(take, m_p1.pos))	// 相対 → 絶対（今の P1 の足元が基準）
		{
			m_libStatus = "制御点が4点未満のため復元できません";
		}
		else
		{
			// 保存時のモデルに戻す。見つからなくても読み込み自体は成功扱いにする
			std::string warn;
			if (!take.p1Model.empty() && !applyModelByName(take.p1Model, m_p1Select, m_meshid))
				warn += "（P1モデル " + take.p1Model + " が見つかりません）";
			if (!take.p2Model.empty() && !applyModelByName(take.p2Model, m_p2Select, m_meshid2))
				warn += "（P2モデル " + take.p2Model + " が見つかりません）";

			// すぐ確認できるよう曲線カメラへ切り替える
			m_camMode = CamMode::Spline;
			m_splineCam.Play();			// 読み込んだ経路を先頭から流す

			m_libStatus = "読み込みました。" + warn;
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("一覧を更新##Refresh")) refreshLibraryLists();	// モーション編集シーンで保存したテイクを拾う

	ImGui::TextDisabled("テイクの作成・編集はモーション編集シーンで行います。");
	if (!m_libStatus.empty()) ImGui::TextWrapped("%s", m_libStatus.c_str());
}