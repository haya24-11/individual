#include "MoveCameraDirector.h"
#include "../CameraTake.h"
#include "../CameraLibrary.h"

void MoveCameraDirector::Init()
{
	m_spline.Init();
	m_active = false;
}

bool MoveCameraDirector::Start(const MoveData& move, const Vector3& anchor, int facing, std::string* error)
{
	if (error) error->clear();
	if (!move.camera.IsSet()) return false;	// カメラの無い技（今流しているものはそのまま）

	CameraTake take;
	std::string err;
	if (!CameraLibrary::Load(move.camera.character, move.name, move.camera.take, take, &err))
	{
		if (error) *error = "テイクを読めません（" + ::TakeKey(move.camera.character, move.name, move.camera.take) + "）: " + err;
		return false;
	}
	// 左向きなら左右反転する。テイクは右向き（+X が前）で作るので、
	// 足元からの相対座標の X と、傾き（ロール）の向きを反対にする
	m_mirrored = move.camera.mirror && facing < 0;
	if (m_mirrored)
	{
		for (CamPoint& p : take.points)
		{
			p.pos.x = -p.pos.x;
			p.roll  = -p.roll;
		}
		take.lookat.x = -take.lookat.x;
	}

	if (!m_spline.RestoreFrom(take, anchor))	// テイクは足元からの相対座標 → 今の足元を基準に絶対座標へ
	{
		if (error) *error = "テイクの制御点が4点未満です";
		return false;
	}
	m_spline.BuildFrameTable();

	m_cam     = move.camera;
	m_facing  = facing;
	m_frame   = 0;
	m_moveEnd = INT_MAX;	// 技がいつ終わるかは、まだ分からない
	m_sample  = CamSample{};
	m_takeKey = ::TakeKey(move.camera.character, move.name, move.camera.take);
	m_active  = true;
	return true;
}

void MoveCameraDirector::Stop()
{
	// 技の最後の F ＝ ここまでに数えた F（この F のキャラはもう技ではない）
	if (m_active && m_moveEnd == INT_MAX) m_moveEnd = m_frame;
}

void MoveCameraDirector::Update(const Vector3& fightPos, const Vector3& fightLook, Camera* cam)
{
	if (!m_active) return;

	++m_frame;
	m_sample = SampleMoveCamera(m_cam, m_spline.FrameCount(), m_frame, m_moveEnd);

	switch (m_sample.phase)
	{
	case CamPhase::Wait:			// 開始 F 前：対戦カメラのまま
		return;
	case CamPhase::Done:			// 戻り終わり：ここで終わり
	case CamPhase::None:
		m_active = false;
		return;
	default:
		break;
	}

	if (!cam) return;
	m_spline.ApplyAtFrame(m_sample.takeFrame, *cam);					// テイクの画
	ApplyMoveCameraBlend(*cam, fightPos, fightLook, m_sample.toFight);	// 戻り中は対戦カメラへ寄せる
}
