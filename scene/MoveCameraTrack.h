#pragma once
#include <climits>
#include <string>
#include "../system/commontypes.h"
#include "../system/Camera.h"
#include "MoveData.h"

// 技のカメラワークの「今どの段階か」を、技の F から求める。
// 状態を持たない計算なので、編集画面のコマ送り（どの F へ飛んでも同じ画）にも、
// 対戦画面（段階4）にも、同じ関数をそのまま使える。
//
//  技（アニメ）  |■■■■■■■■■■■■■■■■■■■■■■■■■■■■|
//  カメラ        |待ち|▶▶▶ 再生 ▶▶▶|＝最後の画＝|～ 戻り ～|対戦カメラ
//                     開始F                    戻り始め
enum class CamPhase
{
	None,		// 技にカメラが無い
	Wait,		// 開始 F より前（対戦カメラのまま）
	Play,		// テイクを流している
	Hold,		// テイクは終わったが、最後の画で止めている（endMode = Hold）
	Return,		// 止めた画から対戦カメラへ戻している
	Done,		// 戻り終わった（対戦カメラ）
};

const char* CamPhaseName(CamPhase phase);	// UI 表示用

struct CamSample
{
	CamPhase phase     = CamPhase::None;
	int      takeFrame = 0;		// 映すテイクの F（0 始まり）。Hold / Return 中は止めた画の F
	float    toFight   = 1.0f;	// 対戦カメラへの混ぜ具合（0 = テイクの画、1 = 対戦カメラ）
};

// cam       : 技のカメラ設定
// takeLen   : テイクの長さ（F）。SplineCamera::FrameCount()
// moveFrame : 技の F（1 始まり）。技が終わったあとも数え続けてよい
// moveEnd   : 技の最後の F。まだ分からない（対戦で技の途中）ときは INT_MAX
CamSample SampleMoveCamera(const MoveCamera& cam, int takeLen, int moveFrame, int moveEnd = INT_MAX);

// view（テイクの画が入っている）を、toFight の割合だけ対戦カメラの画へ寄せる。
// 割合はなめらかに（出だしと終わりをゆっくり）補間する
void ApplyMoveCameraBlend(Camera& view, const Vector3& fightPos, const Vector3& fightLook, float toFight);

// テイクを区別する名前（"キャラ/技/テイク"）
inline std::string TakeKey(const std::string& character, const std::string& move, const std::string& take)
{
	return character + "/" + move + "/" + take;
}
