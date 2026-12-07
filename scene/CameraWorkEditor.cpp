#include "CameraWorkEditor.h"
#include "../Application.h"
#include "../CameraTake.h"
#include "../CameraLibrary.h"
#include "../system/imgui/imgui.h"
#include "../system/renderer.h"
#include "../system/CShader.h"
#include "../system/meshmanager.h"
#include "../system/CDirectInput.h"
#include "../system/collision.h"
#include <algorithm>
#include <cstdio>

// ================================================================ 初期化・更新

void CameraWorkEditor::Init(const Vector3& center)
{
	m_spline.Init();	// 既定の制御点（原点を囲む半径400・高さ150の4点）・マーカー

	// 既定の経路を center を囲むようにずらす。
	// 原点のままだと手前の制御点 (0,150,-400) が編集カメラのすぐ前に来て、緑の球で画面がふさがる
	for (Vector3& p : m_spline.Points()) p += Vector3(center.x, 0.0f, center.z);
	m_spline.Lookat() = center;

	m_view.Init();
	m_view.SetPosition(Vector3(0, 150, -400));
	m_view.SetLookat(Vector3(0, 100, 0));
	m_view.SetUP(Vector3(0, 1, 0));

	// 軸ギズモ（矢印＝円柱の軸＋円錐の先端）
	m_gizmoShaft = std::make_unique<Cylinder>(m_gizmoShaftRad, m_gizmoShaftLen);
	m_gizmoHead  = std::make_unique<Cone>(m_gizmoHeadRad, m_gizmoHeadLen);

	createPreviewTarget();
	refreshLibraryLists();
}

void CameraWorkEditor::Update(float dt)
{
	// F ごとの表は制御点・速度の編集にすぐ付いてくるよう毎 F 作り直す（数百 F ぶんなので軽い）
	m_spline.BuildFrameTable();

	// F を指定して見ている間は、その F の画で止める
	if (m_scrub)
	{
		m_scrubFrame = std::clamp(m_scrubFrame, 0, std::max(m_spline.FrameCount() - 1, 0));
		m_spline.SeekFrame(m_scrubFrame, m_view);
		return;
	}

	if (m_spline.IsActive())
	{
		m_spline.Update(dt, m_view);
	}
	else if (m_spline.PointCount() >= 4)
	{
		// 止まっている間も、今の位置から注視点を見ている画にしておく（プレビューが空にならないように）
		m_view.SetPosition(m_spline.CurrentPos());
		m_view.SetLookat(m_spline.Lookat());
		m_view.SetUP(Vector3(0, 1, 0));
	}
}

// ================================================================ 技のカメラ

bool CameraWorkEditor::LoadTake(const std::string& character, const std::string& move, const std::string& takeName, std::string* error)
{
	CameraTake take;
	std::string err;
	if (!CameraLibrary::Load(character, move, takeName, take, &err))
	{
		if (error) *error = err;
		return false;
	}
	if (!m_spline.RestoreFrom(take, Vector3::Zero))	// 基準位置は P1 の足元（編集画面では原点）
	{
		if (error) *error = "制御点が4点未満のため復元できません";
		return false;
	}
	ClearSelection();

	// ライブラリ欄もこのテイクにしておく（そのまま「保存」すれば同じファイルへ書ける）
	std::snprintf(m_libChar, sizeof(m_libChar), "%s", character.c_str());
	std::snprintf(m_libMove, sizeof(m_libMove), "%s", move.c_str());
	std::snprintf(m_libTake, sizeof(m_libTake), "%s", takeName.c_str());
	refreshLibraryLists();

	m_loadedKey = TakeKey(character, move, takeName);
	m_libStatus = "技のテイクを読み込みました: " + m_loadedKey;
	return true;
}

CamSample CameraWorkEditor::UpdateForMove(const MoveCamera& cam, int moveFrame, int moveEnd,
                                          const Vector3& fightPos, const Vector3& fightLook)
{
	// 制御点・速度の編集にすぐ付いてくるよう、F の表は毎 F 作り直す
	m_spline.BuildFrameTable();

	const CamSample s = SampleMoveCamera(cam, m_spline.FrameCount(), moveFrame, moveEnd);

	// テイクの画（赤いマーカーもこの F の位置へ）→ 段階に応じて対戦カメラへ寄せる
	m_spline.SeekFrame(s.takeFrame, m_view);
	ApplyMoveCameraBlend(m_view, fightPos, fightLook, s.toFight);
	return s;
}

// ================================================================ ギズモ

// マウス位置からワールド空間のレイ（始点・方向）を計算する
bool CameraWorkEditor::computeMouseRay(const Camera& cam, Vector3& outOrigin, Vector3& outDir) const
{
	const float w = (float)Application::GetWidth();
	const float h = (float)Application::GetHeight();

	CDirectInput& in = CDirectInput::GetInstance();
	const int mx = in.GetMousePosX();
	const int my = in.GetMousePosY();

	const float ndcX = (2.0f * mx / w) - 1.0f;
	const float ndcY = 1.0f - (2.0f * my / h);

	const Matrix4x4 invVP = (cam.GetViewMatrix() * cam.GetProjMatrix()).Invert();
	const Vector3 nearP = Vector3::Transform(Vector3(ndcX, ndcY, 0.0f), invVP);
	const Vector3 farP  = Vector3::Transform(Vector3(ndcX, ndcY, 1.0f), invVP);

	outOrigin = nearP;
	outDir = farP - nearP;
	outDir.Normalize();
	return true;
}

// 選択対象の実体（Vector3*）を返す
Vector3* CameraWorkEditor::getPickTarget(PickKind kind, int index)
{
	if (kind == PickKind::ControlPoint)
	{
		if (index >= 0 && index < m_spline.PointCount()) return &m_spline.Points()[index];
		return nullptr;
	}
	if (kind == PickKind::Lookat) return &m_spline.Lookat();
	return nullptr;
}

void CameraWorkEditor::ClearSelection()
{
	m_selectedKind  = PickKind::None;
	m_selectedIndex = -1;
	m_dragAxis      = GizmoAxis::None;
}

// 制御点・注視点のクリック選択とドラッグ移動
void CameraWorkEditor::UpdatePicking(const Camera& viewCam)
{
	namespace Collision = GM31::GE::Collision;	// system/C3DShape.h の Segment クラスと名前が衝突するため別名で修飾

	if (ImGui::GetIO().WantCaptureMouse) return;

	CDirectInput& in = CDirectInput::GetInstance();

	Vector3 rayOrigin, rayDir;
	computeMouseRay(viewCam, rayOrigin, rayDir);

	// --- ドラッグ中：軸上でマウスレイに最も近い点へ移動 ---
	if (m_dragAxis != GizmoAxis::None)
	{
		Vector3* target = getPickTarget(m_selectedKind, m_selectedIndex);
		if (!in.GetMouseLButtonCheck() || !target)
		{
			m_dragAxis = GizmoAxis::None;
			return;
		}

		const Vector3 axisDir =
			(m_dragAxis == GizmoAxis::X) ? Vector3(1, 0, 0) :
			(m_dragAxis == GizmoAxis::Y) ? Vector3(0, 1, 0) :
			                               Vector3(0, 0, 1);

		Collision::Line rayLine{ rayOrigin, rayDir };
		Collision::Line axisLine{ *target, axisDir };
		float s, t;
		Vector3 p1, p2;
		Collision::ClosestDistanceBetweenLines(rayLine, axisLine, s, t, p1, p2);
		*target = p2;
		return;
	}

	// --- クリックした瞬間だけ判定 ---
	if (!in.GetMouseLButtonTrigger()) return;

	// 1. 選択中の点があれば、まずギズモの軸に当たっているか判定
	if (Vector3* target = getPickTarget(m_selectedKind, m_selectedIndex))
	{
		const float axisLen = m_gizmoShaftLen + m_gizmoHeadLen;
		struct AxisDef { GizmoAxis axis; Vector3 dir; };
		const AxisDef axes[3] = {
			{ GizmoAxis::X, Vector3(1, 0, 0) },
			{ GizmoAxis::Y, Vector3(0, 1, 0) },
			{ GizmoAxis::Z, Vector3(0, 0, 1) },
		};

		GizmoAxis best = GizmoAxis::None;
		float bestDist = m_gizmoPickThresh;
		for (const AxisDef& a : axes)
		{
			Collision::Line rayLine{ rayOrigin, rayDir };
			Collision::Line axisLine{ *target, a.dir };
			float s, t;
			Vector3 p1, p2;
			const float dist = Collision::ClosestDistanceBetweenLines(rayLine, axisLine, s, t, p1, p2);
			if (t >= 0.0f && t <= axisLen && dist < bestDist)
			{
				bestDist = dist;
				best = a.axis;
			}
		}
		if (best != GizmoAxis::None)
		{
			m_dragAxis = best;	// ドラッグ開始。選択は維持
			return;
		}
	}

	// 2. 軸に当たらなければ、全対象球への当たり判定で選択
	const Vector3 rayEnd = rayOrigin + rayDir * 20000.0f;
	Collision::Segment raySeg{ rayOrigin, rayEnd };

	PickKind bestKind  = PickKind::None;
	int      bestIndex = -1;
	float    bestT     = 2.0f;	// t∈[0,1] の外側を初期値に

	std::vector<Vector3>& points = m_spline.Points();
	for (int i = 0; i < (int)points.size(); ++i)
	{
		Vector3 hit; float t;
		const float dist = Collision::calcPointLineDist(points[i], raySeg, hit, t);
		if (dist <= 12.0f && t >= 0.0f && t <= 1.0f && t < bestT)
		{
			bestT = t;
			bestKind = PickKind::ControlPoint;
			bestIndex = i;
		}
	}
	{
		Vector3 hit; float t;
		const float dist = Collision::calcPointLineDist(m_spline.Lookat(), raySeg, hit, t);
		if (dist <= 15.0f && t >= 0.0f && t <= 1.0f && t < bestT)
		{
			bestT = t;
			bestKind = PickKind::Lookat;
			bestIndex = -1;
		}
	}

	m_selectedKind  = bestKind;
	m_selectedIndex = bestIndex;
}

// 選択中の点に X(赤)/Y(緑)/Z(青) の矢印ギズモを描画する
void CameraWorkEditor::drawGizmo()
{
	Vector3* target = getPickTarget(m_selectedKind, m_selectedIndex);
	if (!target) return;

	struct AxisDef { Matrix4x4 rot; Color col; };
	const AxisDef axes[3] = {
		{ Matrix4x4::CreateRotationZ(-PI / 2.0f), Color(1, 0, 0, 1) },	// X軸：赤
		{ Matrix4x4::Identity,                    Color(0, 1, 0, 1) },	// Y軸：緑
		{ Matrix4x4::CreateRotationX(PI / 2.0f),  Color(0, 0, 1, 1) },	// Z軸：青
	};
	for (const AxisDef& a : axes)
	{
		const Matrix4x4 base = a.rot * Matrix4x4::CreateTranslation(*target);
		if (m_gizmoShaft) m_gizmoShaft->Draw(base, a.col);
		const Matrix4x4 headOffset = Matrix4x4::CreateTranslation(0, m_gizmoShaftLen, 0);
		if (m_gizmoHead) m_gizmoHead->Draw(headOffset * base, a.col);
	}
}

void CameraWorkEditor::DrawInScene()
{
	ShaderManager::Get<CShader>("Shader3D")->SetGPU();
	m_spline.DrawVisualization();	// 経路（黄）＋現在地（赤）／注視点（青）／制御点（緑）
	drawGizmo();
}

// ================================================================ UI

void CameraWorkEditor::DrawSplineUI()
{
	ImGui::PushID("CameraWorkSpline");
	if (ImGui::TreeNodeEx("再生設定##Playback", ImGuiTreeNodeFlags_DefaultOpen))      { m_spline.DrawPlaybackUI();    ImGui::TreePop(); }
	if (ImGui::TreeNodeEx("フレーム##Frames", ImGuiTreeNodeFlags_DefaultOpen))         { drawFrameUI();                ImGui::TreePop(); }
	if (ImGui::TreeNodeEx("曲線エディター##CurveEditor", ImGuiTreeNodeFlags_DefaultOpen)) { m_spline.DrawCurveEditorUI(); ImGui::TreePop(); }
	if (ImGui::TreeNodeEx("速度##Speed"))                                             { m_spline.DrawSpeedUI();       ImGui::TreePop(); }
	if (ImGui::TreeNodeEx("ロール（ダッチアングル）##Roll"))                          { m_spline.DrawRollUI();        ImGui::TreePop(); }
	ImGui::PopID();
}

// テイクの長さ（F）と、F を指定して見る UI
void CameraWorkEditor::drawFrameUI()
{
	const int count = m_spline.FrameCount();
	ImGui::Text("テイクの長さ: %d F（%.2f 秒）", count, count / 60.0f);
	ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
	ImGui::TextWrapped("基準速度と制御点ごとの速度から、1F = 1/60 秒ずつ進めて数えています（経路 1 周ぶん）。0F が経路の先頭です。");
	ImGui::PopStyleColor();

	if (m_spline.IsActive())
		ImGui::Text("再生中: %d F 目", m_spline.PlayFrame());

	if (ImGui::Checkbox("F を指定して見る##Scrub frames", &m_scrub) && !m_scrub)
		m_spline.SetActive(false);	// やめたときは止まったまま（「先頭から」で再生し直す）

	if (m_scrub)
	{
		const int last = std::max(count - 1, 0);
		ImGui::SliderInt("F##Scrub frame", &m_scrubFrame, 0, last, "%d F");
		if (ImGui::Button("< 前##Scrub prev")) m_scrubFrame = std::max(m_scrubFrame - 1, 0);
		ImGui::SameLine();
		if (ImGui::Button("次 >##Scrub next")) m_scrubFrame = std::min(m_scrubFrame + 1, last);
		ImGui::SameLine();
		ImGui::TextDisabled("ON の間は再生しません");
	}
}

void CameraWorkEditor::refreshLibraryLists()
{
	m_libChars = CameraLibrary::Characters();
	m_libMoves = CameraLibrary::Moves(m_libChar);
	m_libTakes = CameraLibrary::Takes(m_libChar, m_libMove);
}

void CameraWorkEditor::DrawLibraryUI(const Vector3& origin, const std::string& p1Model, const std::string& p2Model)
{
	ImGui::PushID("CameraWorkLibrary");

	// 選んだテキストをバッファへ書き戻す小道具
	auto pickInto = [](const char* id, char* buf, size_t size, const std::vector<std::string>& list) -> bool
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
	ImGui::SeparatorText("キャラクター##Character");
	dirty |= pickInto("既存から選ぶ##Pick character", m_libChar, sizeof(m_libChar), m_libChars);
	dirty |= ImGui::InputText("キャラ名##Character name", m_libChar, sizeof(m_libChar));

	ImGui::SeparatorText("技##Move");
	dirty |= pickInto("既存から選ぶ##Pick move", m_libMove, sizeof(m_libMove), m_libMoves);
	dirty |= ImGui::InputText("技名##Move name", m_libMove, sizeof(m_libMove));

	ImGui::SeparatorText("テイク##Take");
	pickInto("既存から選ぶ##Pick take", m_libTake, sizeof(m_libTake), m_libTakes);
	ImGui::InputText("テイク名##Take name", m_libTake, sizeof(m_libTake));

	if (dirty) refreshLibraryLists();	// キャラや技が変わったら、下位の一覧を追従させる

	ImGui::SeparatorText("保存される内容##Contents");
	ImGui::Text("制御点: %d 個", m_spline.PointCount());
	ImGui::Text("モデル: P1 = %s / P2 = %s", p1Model.c_str(), p2Model.c_str());
	ImGui::Text("基準位置（P1 の足元）: (%.0f, %.0f, %.0f)", origin.x, origin.y, origin.z);
	ImGui::TextDisabled("経路は基準位置からの相対座標で保存されます。対戦画面でも同じ画が撮れます。");

	ImGui::Separator();
	if (ImGui::Button("保存##Save take"))
	{
		CameraTake take;
		m_spline.CaptureTo(take, origin);	// 絶対 → 相対
		take.character = m_libChar;
		take.move      = m_libMove;
		take.name      = m_libTake;
		take.p1Model   = p1Model;
		take.p2Model   = p2Model;

		std::string err;
		if (CameraLibrary::Save(take, &err))
		{
			m_libStatus = std::string("保存しました: ") + m_libChar + " / " + m_libMove + " / " + m_libTake + ".json";
			m_loadedKey = TakeKey(m_libChar, m_libMove, m_libTake);	// 今の経路 ＝ このテイク
			refreshLibraryLists();
		}
		else m_libStatus = "保存できません: " + err;
	}
	ImGui::SameLine();
	if (ImGui::Button("読み込み##Load take"))
	{
		CameraTake take;
		std::string err;
		if (!CameraLibrary::Load(m_libChar, m_libMove, m_libTake, take, &err))
			m_libStatus = "読み込めません: " + err;
		else if (!m_spline.RestoreFrom(take, origin))	// 相対 → 絶対
			m_libStatus = "制御点が4点未満のため復元できません";
		else
		{
			ClearSelection();
			m_spline.Play();	// 読み込んだ経路を先頭から流す
			m_loadedKey = TakeKey(m_libChar, m_libMove, m_libTake);
			m_libStatus = "読み込みました。";
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("削除##Delete take"))
	{
		if (CameraLibrary::Remove(m_libChar, m_libMove, m_libTake))
		{
			m_libStatus = std::string("削除しました: ") + m_libTake + ".json";
			refreshLibraryLists();
		}
		else m_libStatus = "削除できません（ファイルがありません）";
	}
	ImGui::SameLine();
	if (ImGui::Button("一覧を更新##Refresh")) refreshLibraryLists();

	if (!m_libStatus.empty())
	{
		ImGui::Separator();
		ImGui::TextWrapped("%s", m_libStatus.c_str());
	}
	ImGui::PopID();
}

// ================================================================ プレビュー

// プレビュー用のオフスクリーン RT（カラー＋深度）。アプリと同じ解像度・アスペクト
void CameraWorkEditor::createPreviewTarget()
{
	m_rtW = (UINT)Application::GetWidth();
	m_rtH = (UINT)Application::GetHeight();
	if (m_rtW < 1 || m_rtH < 1) return;

	ID3D11Device* dev = Renderer::GetDevice();

	D3D11_TEXTURE2D_DESC cd{};
	cd.Width = m_rtW; cd.Height = m_rtH; cd.MipLevels = 1; cd.ArraySize = 1;
	cd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; cd.SampleDesc.Count = 1;
	cd.Usage = D3D11_USAGE_DEFAULT;
	cd.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
	if (FAILED(dev->CreateTexture2D(&cd, nullptr, m_colorTex.GetAddressOf()))) return;
	if (FAILED(dev->CreateRenderTargetView(m_colorTex.Get(), nullptr, m_rtv.GetAddressOf()))) return;
	if (FAILED(dev->CreateShaderResourceView(m_colorTex.Get(), nullptr, m_srv.GetAddressOf()))) return;

	D3D11_TEXTURE2D_DESC dd{};
	dd.Width = m_rtW; dd.Height = m_rtH; dd.MipLevels = 1; dd.ArraySize = 1;
	dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; dd.SampleDesc.Count = 1;
	dd.Usage = D3D11_USAGE_DEFAULT; dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	if (FAILED(dev->CreateTexture2D(&dd, nullptr, m_depthTex.GetAddressOf()))) return;
	if (FAILED(dev->CreateDepthStencilView(m_depthTex.Get(), nullptr, m_dsv.GetAddressOf()))) return;
}

// スプライン視点でシーンをオフスクリーンへ描く（メインの描画のあとに呼ぶ）
void CameraWorkEditor::RenderPreview(const std::function<void()>& drawScene)
{
	if (!previewOpen || !m_rtv || !m_dsv) return;

	ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();

	// 今の RT／ビューポートを控える（OMGetRenderTargets は参照を返すので後で Release）
	ID3D11RenderTargetView* sRTV = nullptr;
	ID3D11DepthStencilView* sDSV = nullptr;
	ctx->OMGetRenderTargets(1, &sRTV, &sDSV);
	UINT nvp = 1; D3D11_VIEWPORT sVP{};
	ctx->RSGetViewports(&nvp, &sVP);

	ID3D11RenderTargetView* rtv = m_rtv.Get();
	ctx->OMSetRenderTargets(1, &rtv, m_dsv.Get());
	D3D11_VIEWPORT vp{};
	vp.Width = (float)m_rtW; vp.Height = (float)m_rtH; vp.MaxDepth = 1.0f;
	ctx->RSSetViewports(1, &vp);
	const float clr[4] = { 0.10f, 0.10f, 0.12f, 1.0f };
	ctx->ClearRenderTargetView(rtv, clr);
	ctx->ClearDepthStencilView(m_dsv.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

	m_view.Draw();		// スプライン視点の view/proj
	drawScene();

	// メインの RT／ビューポートへ戻す（戻さないと後の ImGui 描画・present が壊れる）
	ctx->OMSetRenderTargets(1, &sRTV, sDSV);
	ctx->RSSetViewports(1, &sVP);
	if (sRTV) sRTV->Release();
	if (sDSV) sDSV->Release();
}

void CameraWorkEditor::DrawPreviewWindow()
{
	if (!previewOpen || !m_srv) return;

	ImGui::SetNextWindowSize(ImVec2(560, 360), ImGuiCond_FirstUseEver);
	if (ImGui::Begin("カメラワーク プレビュー###CameraWork Preview", &previewOpen))
	{
		// 窓のサイズに合わせて拡大（アスペクト維持）
		ImVec2 avail = ImGui::GetContentRegionAvail();
		avail.x = std::max(avail.x, 1.0f);
		avail.y = std::max(avail.y, 1.0f);
		const float aspect = (m_rtH > 0) ? (float)m_rtW / (float)m_rtH : 1.0f;
		float w = avail.x, h = w / aspect;
		if (h > avail.y) { h = avail.y; w = h * aspect; }
		ImGui::Image((ImTextureID)(size_t)m_srv.Get(), ImVec2(w, h));
	}
	ImGui::End();
}
