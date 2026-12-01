#pragma once
#include <memory>
#include <string>
#include "system/commontypes.h"
#include "system/CAnimationMeshBlender.h"
#include "system/BoneCombMatrix.h"
#include "MotionLibrary.h"
#include "InputBuffer.h"

// キャラの状態。状態ごとに「受け付ける入力」と「動きが終わったあとの行き先」が決まる
enum class CharState
{
	Stand,		// 構え（入力を受け付ける）
	Walk,		// 前歩き / 後ろ歩き（レバーを入れている間ループ）
	Step,		// 前ステップ / バックステップ
	Jump,		// 垂直 / 前 / 後ろジャンプ
	Attack,		// 技
	CrouchDown,		// しゃがみ始め
	Crouch,			// しゃがみ中（ループ）
	CrouchUp,		// 立ち上がり
	CrouchGuard,	// しゃがみガード（最後のキーで止めてガードの形を保つ）
	CrouchGuardEnd,	// ガードをやめてしゃがみへ

};

// 状態ごとに使うモーション名。キャラごとに差し替えられるようにまとめておく
struct MotionSet
{
	std::string stepFwd  = "Forward Step";
	std::string stepBack = "Back Step";
	std::string jumpUp   = "Vertical Jump";
	std::string jumpFwd  = "Forward Jump";
	std::string jumpBack = "Back Jump";
	std::string attack   = "Uppercut Jab";
	std::string crouchDown = "Crouch Down";
	std::string crouch = "Crouch Idle";
	std::string crouchUp = "Crouch Up";
	std::string guard = "Crouch Guard";
	std::string guardEnd = "Crouch Guard End";
	std::string walkFwd  = "Walk Forward";
	std::string walkBack = "Walk Back";
};

// 格闘キャラの元になるクラス
// モデルを読み込み、入力から状態を決めて、モーションを整数フレームで再生して描く
class Character
{
public:
	virtual ~Character() = default;

	// モデルを読み込んで構え（idleName）をループ再生する。lib は FightScene の共有キャッシュ
	bool Init(MotionLibrary* lib, const std::string& modelPath, const std::string& texDir);

	// モーションを先頭から再生する。loop=false なら最後のキーで止まり、次の動きは Control が決める
	bool Play(const std::string& name, bool loop);

	// 入力を見て次の動きを決める。毎F、Update の前に呼ぶ（P2 のように呼ばなければ構えのまま）
	void Control(const InputBuffer& in);

	CharState State() const { return m_state; }
	static const char* StateName(CharState s);		// デバッグ表示用

	virtual void Update();		// 1F（1/60秒）進める
	void Draw();				// スキンメッシュを描く
	void DrawShadow();			// 影用：深度だけを描く（ShadowMap::BeginCaster〜EndCaster の間で呼ぶ）

	Matrix4x4 World() const;	// 拡大 → 向き → 位置 の行列（描画・当たり判定で共通）
	const CAnimationMeshBlender* Mesh() const { return m_mesh.get(); }
	bool IsReady() const { return m_mesh && m_current; }
	const std::string& CurrentName() const { return m_currentName; }
	int Frame() const { return m_frame; }

	int  Key() const { return m_key; }				// 今表示しているキー番号
	int  Keys() const { return m_keys; }			// 再生中モーションの総キー数
	bool IsLooping() const { return m_loop; }		// ループ中（＝構えなど、技の途中ではない）
	int  Facing() const { return (faceY < 0.0f) ? 1 : -1; }	// 右向き=1 / 左向き=-1

	// 位置を直接置き換える。ルートモーションの差分も取り直す（ワープした量を歩幅と勘違いしないように）
	void Warp(const Vector3& p) { pos = p; m_rootValid = false; }

	Vector3     pos{};			// 足元の位置
	float       faceY = 0.0f;	// Y軸回りの向き（-PI/2 = 右向き）
	float       scale = 1.0f;
	std::string idleName = "Fight Idle";
	bool        applyRootMotion = true;	// アニメの歩幅ぶんだけ pos を動かす
	MotionSet   motions;		// 状態ごとのモーション名


protected:
	static constexpr int kKeysPerSec = 30;	// モーションのキー数/秒
	static constexpr int kGameFps = 60;	// ゲームの更新回数/秒

	MotionLibrary* m_lib = nullptr;
	std::unique_ptr<CAnimationMeshBlender> m_mesh;
	BoneCombMatrix m_bones;

	aiAnimation* m_current = nullptr;
	std::string  m_currentName;
	int  m_keys = 0;		// 再生中モーションの総キー数
	int  m_frame = 0;		// 再生開始からのゲームフレーム数
	bool m_loop = true;
	int  m_key = 0;		// 最後に Update したキー番号（表示用）

	// 構え中に技・移動を始める。始めたら true。派生キャラで技を増やすときは上書きする
	virtual bool tryStartMove(const InputBuffer& in);

	// 状態を変えてモーションを再生する（モーションが無ければ状態も変えない）
	void enter(CharState s, const std::string& motion, bool loop);

	// しゃがみ始め・ガードをやめた後の行き先を、今のレバーで決める（1=ガード / 2・3=しゃがみ / それ以外=立ち上がり）
	void settleCrouch(const InputBuffer& in);

	// 立ち・歩き中のレバー：6 で前歩き、4 で後ろ歩き、離したら構え
	void updateWalk(const InputBuffer& in);

	CharState m_state    = CharState::Stand;
	bool      m_finished = false;	// 1回再生のモーションが最後まで行った

	// ルートモーション：前フレームの腰の位置との差分だけ pos を動かす
	void  applyRoot(int key);
	bool  m_rootValid = false;	// 前フレームのルート位置を持っているか
	float m_rootPrevX = 0.0f;
	float m_rootPrevZ = 0.0f;
};