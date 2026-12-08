#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "system/commontypes.h"
#include "system/CAnimationMeshBlender.h"
#include "system/BoneCombMatrix.h"
#include "system/collision.h"
#include "MotionLibrary.h"
#include "InputBuffer.h"
#include "scene/MoveData.h"
#include "scene/Hurtbox.h"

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
	CrouchGuard,	// しゃがみガード中（1 を入れていて攻撃をガードした。Crouch Guard Hit が終わるまで動けない）
	CrouchGuardEnd,	// ガードの形からしゃがみへ戻る
	CrouchAttack,	// しゃがみ攻撃（終わったらレバーに合わせてしゃがみ・ガード・立ち上がりへ）
	Hit,			// やられ（攻撃を受けてのけぞる。終わったら構えへ）
	StandGuard,		// 立ちガード中（4 を入れていて攻撃をガードした。Stand Guard Hit が終わるまで動けない。終わったら構えへ）

};

// 攻撃ボタンの番号。MotionSet の技の表（standAttack / crouchAttack）を引くのに使う
enum AttackButton { AtkLP, AtkHP, AtkLK, AtkHK, AtkCount };

// 状態ごとに使うモーション名。キャラごとに差し替えられるようにまとめておく
struct MotionSet
{
	std::string stepFwd  = "Forward Step";
	std::string stepBack = "Back Step";
	std::string jumpUp   = "Vertical Jump";
	std::string jumpFwd  = "Forward Jump";
	std::string jumpBack = "Back Jump";
	std::string crouchDown = "Crouch Down";
	std::string crouch = "Crouch Idle";
	std::string crouchUp = "Crouch Up";
	std::string guard = "Crouch Guard";				// しゃがみ → ガードの形（今は使っていない。ガードは攻撃を受けたときだけ）
	std::string guardHit = "Crouch Guard Hit";		// しゃがみガードで攻撃を受けた
	std::string standGuardHit = "Stand Guard Hit";	// 立ちガードで攻撃を受けた（最後のキーが構えと同じ形）
	std::string guardEnd = "Crouch Guard End";
	std::string walkFwd  = "Walk Forward";
	std::string walkBack = "Walk Back";
	std::string hitStand = "Hit Ground";	// 立ちやられ

	// 技の表。[AttackButton] で引く（弱P・強P・弱K・強K の順）。
	// 入れるのは技名（MoveLibrary/<技名>.json）。技データが無い名前は、同じ名前のモーションをそのまま再生する
	// 対戦画面の「ボタンの技」で選び直して ButtonConfig.json に保存できる
	std::string standAttack[AtkCount]  = { "Stand Jab",  "Stand Heavy Punch",  "Stand Light Kick",  "Stand Heavy Kick"  };
	std::string crouchAttack[AtkCount] = { "Crouch Jab", "Crouch Heavy Punch", "Crouch Light Kick", "Crouch Heavy Kick" };
};

// 格闘キャラの元になるクラス
// モデルを読み込み、入力から状態を決めて、モーションを整数フレームで再生して描く
class Character
{
public:
	virtual ~Character() = default;

	// モデルを読み込んで構え（idleName）をループ再生する。lib は FightScene の共有キャッシュ
	bool Init(MotionLibrary* lib, const std::string& modelPath, const std::string& texDir);

	// モーションを先頭から再生する。loop=false なら最後のキーで止まり、次の動きは Control が決める。
	// blendFrames > 0 なら、切り替えた瞬間の姿勢からその F 数かけて新しいモーションへ混ぜる（見た目だけ）
	bool Play(const std::string& name, bool loop, int blendFrames = 0);

	// 技を出す。MoveLibrary に同じ名前の技データがあれば、その素材モーションを「使う範囲（clipBegin〜clipEnd）・速度」で再生する
	// （モーション編集で見たフレームと同じになる）。技データが無ければ、同じ名前のモーションをそのまま再生する
	bool PlayMove(const std::string& name, bool loop, int blendFrames = 0);
	const std::string& CurrentMove() const { return m_moveName; }	// 今出している技の名前（技データ・技カメラを探す名前）
	void ReloadMoves() { m_moveCache.clear(); }						// 技データを読み直す（モーション編集で保存し直したとき）

	// 入力を見て次の動きを決める。毎F、Update の前に呼ぶ（P2 のように呼ばなければ構えのまま）
	void Control(const InputBuffer& in);

	CharState State() const { return m_state; }
	static const char* StateName(CharState s);		// デバッグ表示用

	virtual void Update();		// 1F（1/60秒）進める
	void Draw();				// スキンメッシュを描く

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
	bool        applyRootMotion = true;	// アニメの歩幅ぶんだけ pos を動かす（ステップ・ジャンプなど。歩きは下の速さで動かす）

	// 歩きの速さ（ワールドの cm / F）。歩きはアニメの腰の動きを使わず、この速さで一定に動かす（アニメは見た目だけ）
	// 既定値は今の歩きモーションの歩幅に合わせてある（前：1周 26cm / 40F、後ろ：1周 22cm / 48F）ので、足が滑らない
	float       walkFwdSpeed  = 0.65f;
	float       walkBackSpeed = 0.46f;

	// 押し合い判定の横幅の半分（ワールドの cm。scale を掛ける前）。アニメには追従させない
	float       pushHalfWidth = 26.0f;
	float       PushHalf() const { return pushHalfWidth * scale; }

	// 押し合いの箱の高さ（地上。cm、scale を掛ける前）。空中の相手との判定にだけ使う（地上どうしは X だけで決まる）
	float       pushHeight = 60.0f;
	bool        IsAirborne() const { return m_state == CharState::Jump; }

	// 押し合いの箱の上下（ワールドの Y）。地上は足元から pushHeight、空中は足首から頭まで（ボーンから取る）
	void        PushRangeY(float& bottom, float& top) const;

	// 押し合いの箱（system の AABB）。X は足元 ± PushHalf、Y は PushRangeY。
	// 2D格闘なので Z は全員同じ幅（±kBoxHalfZ）にして、Z では必ず重なるようにする
	static constexpr float kBoxHalfZ = 1.0f;
	GM31::GE::Collision::BoundingBoxAABB PushBox() const;
	MotionSet   motions;		// 状態ごとのモーション名

	// --- 当たり判定 ---
	// 今の F に出ている攻撃判定（ワールドの長方形）。技の途中で、技データ（MoveLibrary/<技名>.json）に判定があるときだけ。
	// keys を渡すと、out と同じ並びで元の判定データ（やられモーションなど）も返す
	void HitRects(std::vector<HurtRect>& out, std::vector<const HitboxKey*>* keys = nullptr) const;
	// やられ判定（ワールドの長方形）。形は HurtboxConfig.json（どの技でも共通）
	void HurtRects(std::vector<HurtRect>& out) const;

	// 1つの技が当たるのは1回だけ。当てたら MarkHit、次の動きを始めると（Play で）また当てられる
	bool CanHit() const { return !m_hitUsed; }
	void MarkHit()      { m_hitUsed = true; }

	// 攻撃を受けた：やられモーションを先頭から再生する（やられ中にもう一度当たっても先頭から）。
	// motion は当てた判定が決めたやられ（空、または見つからなければ motions.hitStand）
	void TakeHit(const std::string& motion = std::string());

	// ガードできるか：立ち（構え・歩き）で 4（後ろ）、しゃがみで 1（後ろ下）を入れている。
	// 攻撃が当たったとき、これが true ならやられの代わりに Guard を呼ぶ
	bool CanGuard() const;
	// 攻撃をガードした：立ちなら motions.standGuardHit（終わったら構えへ）、
	// しゃがみなら motions.guardHit（終わったらしゃがみへ）を先頭から再生する
	void Guard();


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
	int   m_clipBegin = 0;		// 再生するキーの範囲（FBX のキー番号）。Play で全体、PlayMove で技データの範囲
	int   m_clipEnd   = 0;
	float m_speed     = 1.0f;	// 再生速度の倍率（技データの speed）
	std::string m_moveName;		// 今出している技の名前。Play ならモーション名と同じ

	// 構え中に技・移動を始める。始めたら true。派生キャラで技を増やすときは上書きする
	virtual bool tryStartMove(const InputBuffer& in);

	// この F に押された攻撃ボタン（AtkLP など）。無ければ -1。
	// 同時に押したら 強K → 強P → 弱K → 弱P の順で1つだけ選ぶ
	static int pressedAttack(const InputBuffer& in);

	// 状態を変えてモーションを再生する（モーションが無ければ状態も変えない）
	void enter(CharState s, const std::string& motion, bool loop, int blendFrames = 0);
	// 技を出して状態を変える（PlayMove を使う。1回再生）
	void enterMove(CharState s, const std::string& move, int blendFrames = 0);

	// しゃがみ始め・ガードをやめた後の行き先を、今のレバーで決める（1・2・3=しゃがみ / それ以外=立ち上がり）
	void settleCrouch(const InputBuffer& in);

	// 立ち・歩き中のレバー：6 で前歩き、4 で後ろ歩き、離したら構え
	void updateWalk(const InputBuffer& in);

	CharState m_state    = CharState::Stand;
	bool      m_finished = false;	// 1回再生のモーションが最後まで行った

	// 歩き：向き（m_walkDir）と walkFwdSpeed / walkBackSpeed で、毎 F 一定の量だけ pos を動かす
	void  applyWalk();
	int   m_walkDir = 0;		// 歩きの向き（前 +1 / 後ろ -1）。updateWalk が決める

	// ルートモーション：前フレームの腰の位置との差分だけ pos を動かす
	void  applyRoot(int key);
	bool  m_rootValid = false;	// 前フレームのルート位置を持っているか
	float m_rootPrevX = 0.0f;
	float m_rootPrevZ = 0.0f;

	// 切り替えのブレンド（見た目の姿勢だけを混ぜる。状態・フレーム数・ルートモーションは新しいモーションのもの）
	// 攻撃の出だしは混ぜない（技の出が遅れて見えるため）
	static constexpr int kBlendMove = 4;		// 構え・歩きの出入りを混ぜる F 数
	static constexpr int kBlendCrouchAttack = 2;	// 立ちからしゃがみ攻撃を出すときだけ混ぜる F 数（腰の高さの差をつなぐ）
	static constexpr int kBlendGuard = 3;			// 今の形からガードの形へ混ぜる F 数（手の位置の差をつなぐ）
	const aiAnimation* m_blendFrom    = nullptr;	// 切り替える前のモーション
	int                m_blendFromKey = 0;			// 切り替えた瞬間のキー（混ぜている間ここで止める）
	int                m_blendTotal   = 0;			// 混ぜる F 数
	int                m_blendLeft    = 0;			// 残りの F 数（0 なら混ぜていない）

	// 当たり判定
	bool m_hitUsed = false;		// この技はもう当たった
	int  m_guardDir = 5;		// 今のレバー（テンキーの向き。4＝後ろ、1＝後ろ下）。ガードできるかを決めるため Control が毎 F 覚える
	bool IsCrouching() const;	// しゃがんでいる（しゃがみ始め・しゃがみ・しゃがみガード・ガード解除）
	// 技データのキャッシュ（技名 → 技データ。ファイルが無い技は nullptr を入れて、毎回読みに行かない）
	mutable std::map<std::string, std::unique_ptr<MoveData>> m_moveCache;
	const MoveData* moveData(const std::string& name) const;
	bool IsAttacking() const { return m_state == CharState::Attack || m_state == CharState::CrouchAttack; }
};