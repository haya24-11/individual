#include "MoveCameraTrack.h"
#include <algorithm>

namespace
{
	// 戻り始める技の F（この F から Return）。
	//   テイクを流し終えた次の F と、技が終わった次の F のどちらで戻るかを、設定で決める
	int ReleaseFrame(const MoveCamera& cam, int takeLen, int moveEnd)
	{
		const int takeDone  = cam.startFrame + takeLen;							// テイクを流し終えた次の F
		const int afterMove = (moveEnd == INT_MAX) ? INT_MAX : moveEnd + 1;	// 技が終わった次の F

		// テイクが先に終わったとき：すぐ戻す / 技が終わるまで最後の画で止める
		int release = (cam.endMode == CamEnd::Hold) ? std::max(takeDone, afterMove) : takeDone;

		// 技が先に終わったとき：テイクの途中でも戻す
		if (cam.cutAtMoveEnd) release = std::min(release, afterMove);
		return release;
	}
}

const char* CamPhaseName(CamPhase phase)
{
	switch (phase)
	{
	case CamPhase::Wait:   return "開始待ち（対戦カメラ）";
	case CamPhase::Play:   return "再生";
	case CamPhase::Hold:   return "最後の画で止める";
	case CamPhase::Return: return "対戦カメラへ戻り中";
	case CamPhase::Done:   return "戻り終わり（対戦カメラ）";
	default:               return "カメラなし";
	}
}

CamSample SampleMoveCamera(const MoveCamera& cam, int takeLen, int moveFrame, int moveEnd)
{
	CamSample s;	// None：対戦カメラのまま
	if (!cam.IsSet() || takeLen <= 0) return s;

	// 開始 F より前
	const int t = moveFrame - cam.startFrame;	// テイクの何 F 目か（0 始まり）
	if (t < 0)
	{
		s.phase = CamPhase::Wait;
		return s;
	}

	const int release = ReleaseFrame(cam, takeLen, moveEnd);

	// 技が開始 F より先に終わった：カメラは一度も流れない
	if (release <= cam.startFrame)
	{
		s.phase = CamPhase::Done;
		return s;
	}

	// 戻り始める前：テイクを流す（流し終えたら最後の画で止める）
	if (moveFrame < release)
	{
		s.phase     = (t < takeLen) ? CamPhase::Play : CamPhase::Hold;
		s.takeFrame = std::min(t, takeLen - 1);
		s.toFight   = 0.0f;
		return s;
	}

	// 戻り：最後に映した画から、returnFrames かけて対戦カメラへ
	s.takeFrame = std::clamp(release - 1 - cam.startFrame, 0, takeLen - 1);
	const int k = moveFrame - release + 1;		// 戻りの何 F 目か（1 始まり）
	if (k > cam.returnFrames)
	{
		s.phase = CamPhase::Done;
		return s;
	}
	s.phase   = CamPhase::Return;
	s.toFight = (float)k / (float)cam.returnFrames;	// ここに来るとき returnFrames >= 1
	return s;
}

void ApplyMoveCameraBlend(Camera& view, const Vector3& fightPos, const Vector3& fightLook, float toFight)
{
	if (toFight <= 0.0f) return;	// テイクの画のまま

	float w = std::clamp(toFight, 0.0f, 1.0f);
	w = w * w * (3.0f - 2.0f * w);	// smoothstep：出だしと終わりをゆっくり

	view.SetPosition(Vector3::Lerp(view.GetPosition(), fightPos, w));
	view.SetLookat(Vector3::Lerp(view.GetLookat(), fightLook, w));

	// ロール（ダッチアングル）も水平へ戻す
	Vector3 up = Vector3::Lerp(view.GetUP(), Vector3(0, 1, 0), w);
	if (up.LengthSquared() < 1e-8f) up = Vector3(0, 1, 0);
	up.Normalize();
	view.SetUP(up);
}
