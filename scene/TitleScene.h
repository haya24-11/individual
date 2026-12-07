#pragma once
#include <memory>
#include <cstdint>
#include "../system/commontypes.h"
#include "../system/SceneClassFactory.h"
#include "../system/IScene.h"
#include "../system/Camera.h"
#include "../system/CSprite.h"
#include "FightingCamera.h"
#include "../MotionLibrary.h"
#include "../Character.h"

// タイトル画面（骨組み）
// 対戦画面と同じ床・壁・2人のキャラを置き、構えのアニメーションだけを流す（入力では動かさない）。
// Enter / Space（またはツール窓のボタン）で対戦画面へ移る。
// ロゴ・メニュー・フェードは、この上に足していく
class TitleScene : public IScene
{
public:
	void init() override;
	void update(uint64_t deltatime) override;
	void draw(uint64_t deltatime) override;
	void dispose() override;

private:
	void drawToolsUI();				// ツール窓（対戦へ移るボタン）
	void goToFight();				// 対戦画面へ移る（次の F の頭で切り替わる）
	void goToEditor();				// モーション編集画面へ移る（次の F の頭で切り替わる）

	Camera         m_camera;		// メインカメラ
	FightingCamera m_fightCam;		// 対戦画面と同じ「2人を正面から映す」カメラ

	MotionLibrary m_motionLib;		// モーションの一覧と読み込み済みキャッシュ（このシーン用）
	Character     m_p1;				// 左のキャラ（構えをループ）
	Character     m_p2;				// 右のキャラ（構えをループ）

	std::unique_ptr<CSprite> m_floor;	// 床（対戦画面と同じタイル）
	std::unique_ptr<CSprite> m_wall;	// 奥の壁
	float m_wallZ = 600.0f;				// 壁の奥行き位置（キャラは Z=0）
};

REGISTER_CLASS(TitleScene)
