#pragma once
#include <climits>
#include <string>
#include "../system/commontypes.h"
#include "../system/Camera.h"
#include "MoveData.h"
#include "MoveCameraTrack.h"
#include "SplineCamera.h"

// 対戦画面で、技にひもづいたカメラワーク（テイク）を流す係。
//   技が始まったら Start → 毎 F Update → 技が終わったら Stop。
//   何 F 目にどの画を映すかは SampleMoveCamera（編集画面のタイムラインと同じ計算）で決める。
//   技のアニメには一切さわらない（カメラが技の F を見て動くだけ）
class MoveCameraDirector
{
public:
	void Init();

	// 技が始まった F に呼ぶ。技にカメラがあればテイクを読み込んで流し始める。
	// anchor は技を出した瞬間の足元（技の間は動かさない）、facing は向き（右 = 1 / 左 = -1）。
	// 左向きで、技のカメラ設定が mirror なら、テイクを左右反転して流す。
	// 流し始めたら true。カメラが無い技なら false（error は空）、読めなかったら false（error に理由）
	bool Start(const MoveData& move, const Vector3& anchor, int facing, std::string* error = nullptr);

	// 技が終わった（次の技へ移った・被弾した）F に呼ぶ。設定に従って戻りへ入る
	void Stop();

	// すぐやめる（シーン切り替え・手動カメラなど）
	void Cancel() { m_active = false; }

	// 毎 F 1 回。fightPos / fightLook は今の対戦カメラの画（戻り先）。
	// cam が nullptr でなければ、技カメラの画をそこへ書く（Wait / Done のときは書かない）
	void Update(const Vector3& fightPos, const Vector3& fightLook, Camera* cam);

	bool IsActive() const { return m_active; }					// 流している・戻している途中か
	bool MoveRunning() const { return m_active && m_moveEnd == INT_MAX; }	// 技がまだ続いているか
	const CamSample&   Sample() const   { return m_sample; }
	const std::string& TakeKey() const  { return m_takeKey; }
	int                Frame() const    { return m_frame; }		// Start からの F（技の F と同じ数え方）
	int                TakeLength() const { return m_spline.FrameCount(); }
	bool               Mirrored() const { return m_mirrored; }		// 左右反転して流しているか

private:
	SplineCamera m_spline;				// 流すテイク（編集はしない）
	MoveCamera   m_cam;					// 技のカメラ設定
	bool         m_active  = false;
	int          m_frame   = 0;			// Start からの F。Update の頭で +1 するので、技の 1F 目に 1 になる
	int          m_moveEnd = INT_MAX;	// 技の最後の F（Stop で決まる）
	int          m_facing  = 1;
	bool         m_mirrored = false;	// 左右反転して流しているか
	CamSample    m_sample;
	std::string  m_takeKey;				// "キャラ/技/テイク"
};
