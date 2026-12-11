#pragma once
#include <memory>
#include <array>
#include <vector>
#include <cstdint>
#include <string>
#include "../system/commontypes.h"
#include "../system/SceneClassFactory.h"
#include "../system/IScene.h"
#include "../system/C3DShape.h"
#include "../system/Camera.h"
#include "../system/CStaticMesh.h"
#include "../system/CStaticMeshRenderer.h"
#include "../system/CSprite.h"
#include "../system/CAnimationMeshBlender.h"
#include "../system/CAnimationData.h"
#include "../system/BoneCombMatrix.h"
#include "FreeFlyCamera.h"
#include "SplineCamera.h"
#include "FightingCamera.h"
#include "DepthOfField.h"
#include "MoveCameraDirector.h"
#include "../MotionLibrary.h"
#include "../InputBuffer.h"
#include "../Character.h"

class FightScene : public IScene
{
	// 現在の姿勢を表すクォータニオン
	Quaternion m_RotationQ{};

	// 現在の姿勢を表す行列
	Matrix4x4 m_RotationMtx{};

	Matrix4x4 m_ScaleMtx{};
public:
	explicit FightScene();
	void update(uint64_t deltatime) override;
	void draw(uint64_t deltatime) override;
	void init() override;
	void dispose() override;
	void debugRubikCubeLocalRotation();
	void drawMainToolsUI();		// 全機能を1つのウィンドウにまとめて描く

	void debugModelSelect(const char* title, int& selectedIndex, std::string& meshId);
	std::string ensureModelLoaded(int index);	// 未ロードならLoad+Registerしてmeshidを返す

private:
	Camera m_camera;									// 固定カメラ
	std::array<std::unique_ptr<Segment>,3> m_segments;	// ローカル軸表示用線分
	bool m_showAxes = false;							// 原点の座標軸を表示する（デバッグタブ）

	// 板ポリ（テクスチャ付き矩形ポリゴン）
	std::unique_ptr<CSprite> m_sprite;

	// 奥の壁（地面と同じ床タイル）。キャラの奥側（+Z）に立てる
	std::unique_ptr<CSprite> m_wall;
	float m_wallZ = 600.0f;		// 壁の奥行き位置（キャラは Z=0 に立っている）
	bool  m_showSideWalls = true;	// 左右の壁（ステージ端 ±m_stageHalf）を描く。板は m_wall を回して使い回す

	// カメラ（メイン: 格ゲー基本⇔スプライン）
	// カメラワーク（スプライン）の編集はモーション編集シーンで行う。ここでは保存したテイクを読み込んで再生するだけ
	enum class CamMode { Fighting, Spline };
	CamMode        m_camMode = CamMode::Fighting;	// 既定は基本カメラ
	SplineCamera   m_splineCam;						// 曲線カメラ（再生専用）
	FightingCamera m_fightCam;						// 格ゲー基本カメラ
	DepthOfField   m_dof;							//被写界深度（ポストエフェクト）

	// 技カメラ：技を出したとき、その技にひもづいたテイクを流す（技データ MoveLibrary/<技名>.json の camera）
	MoveCameraDirector m_moveCam;
	bool        m_moveCamEnabled = true;			// 技カメラを使う
	std::string m_moveCamStatus;					// 直前に流した・流せなかった技（UI 表示用）
	void updateMoveCameraTrigger();					// P1 の技の始まり・終わりを見て、技カメラを始める・止める


	// 手動フリー操作（メイン画面）
	FreeFlyCamera  m_manualFly;						// 手動フリー操作（メイン・DirectInput）
	bool m_manualCam     = false;					// 手動でメインカメラを飛ばす
	bool m_prevManualCam = false;					// 立ち上がり検出

	void drawSceneGeometry();	// 3D描画本体

	// 今表示しているメッシュのID
	std::string m_meshid{};		// player1 の表示メッシュID
	std::string m_meshid2{};	// player2 の表示メッシュID
	int m_p1Select = 14;			// Player1 のコンボ選択index
	int m_p2Select = 14;			// Player2 のコンボ選択index（P1 と同じ X Bot.fbx）

	// ---- カメラワーク再生（カメラタブ）。保存・編集はモーション編集シーンで行う ----
	void drawCameraWorkPlayUI();	// テイクを選んで読み込む
	void refreshLibraryLists();		// フォルダを走査して一覧キャッシュを更新

	// ファイル名（"X Bot.fbx" 等）からカタログを逆引きしてモデルを適用する。
	// 見つからなければ false（消したモデルのテイクを読んでも落ちないように）
	bool applyModelByName(const std::string& fileName, int& selectIndex, std::string& meshId);

	// 入力バッファ。日本語は UTF-8 で1文字3バイトなので余裕を取る
	char m_libChar[128] = "kiyo";
	char m_libMove[128] = "";
	char m_libTake[128] = "take1";

	// 一覧のキャッシュ。毎フレーム directory_iterator を回すのは無駄なので、
	// 選択が変わった時とボタンを押した時だけ更新する
	std::vector<std::string> m_libChars;
	std::vector<std::string> m_libMoves;
	std::vector<std::string> m_libTakes;

	std::string m_libStatus;		// 直前の操作結果（画面に表示する）


	







	MotionLibrary m_motionLib;			// モーションの一覧と読み込み済みキャッシュ（P1・P2 で共有）

	Character   m_p1;							// プレイヤー1（位置・向き・モーションをまとめて持つ）
	InputBuffer m_p1Input;			// P1 の入力の履歴
	int m_dbgStepFwd = 0;			// 66 の成立を表示する残りF（確認用）
	int m_dbgStepBack = 0;			// 44 の成立を表示する残りF（確認用）

	int			m_motionSelect = 0;
	bool		m_motionSelectLoop = true;
	int			m_attackSlot = 0;		// 技を割り当てる枠（0〜3 立ち弱P〜強K / 4〜7 しゃがみ弱P〜強K）

	Character m_p2;		// プレイヤー2（位置・向き・モーションをまとめて持つ）
	InputBuffer m_p2Input;	// P2 の入力（今は毎 F 空。やられが終わったら構えへ戻すために Control を呼ぶ）

	// --- 攻撃の当たり判定（立ち位置を直した後に調べる）---
	// 攻撃判定（赤）とやられ判定（緑）が重なったら、攻撃側は「当てた」、受けた側はのけぞる。1つの技は1回だけ当たる
	void resolveHits();
	// atk の攻撃判定が def のやられ判定に重なっていれば、当たった判定（やられモーションを持つ）を返す。当たらなければ nullptr
	const HitboxKey* hitConnects(const Character& atk, const Character& def) const;
	int         m_hitCount = 0;		// ヒットした回数（確認用）
	int         m_guardCount = 0;	// ガードされた回数（確認用）
	int         m_p2Guard = 0;		// 確認用：P2 のレバー。0＝何もしない / 1＝4（後ろ＝立ちガード）/ 2＝1（後ろ下＝しゃがみガード）を入れっぱなし
	std::string m_lastHit;			// 直前のヒット（「P1 → P2  Stand Jab 3F」のように表示する）


	// --- 立ち位置の決まり（毎 F、2人が動いた後に 画面端 → ステージ端 → 押し合い → ステージ端 の順で直す）---
	void resolveScreenEdge();	// 画面端：2人が m_maxSeparation より離れないようにする（離れようとした側を止める）
	void resolvePush();			// P1・P2 の押し合い判定。上下も重なっていたら半分ずつ外へ押し戻す
	void resolveStageEdge();	// ステージ端：外へ出さない。端で押し戻せなかった分は相手を下げる
	void faceEachOther();		// 地上で動きの途中でなければ、相手の方を向く

	float m_stageHalf     = 700.0f;		// ステージ端（中心からの距離）。押し合いの箱の外側がここで止まる
	float m_maxSeparation = 700.0f;		// 画面端（2人の足元の X の最大の距離）
	float m_prevX1 = -150.0f;			// 前の F の P1・P2 の X（この F に相手から離れる向きへ動いた量を求める）
	float m_prevX2 =  150.0f;

	float m_lastSide = 1.0f;	// 最後に分かっていた並び（P2 が P1 の右なら +1）。2人が同じ X になったときに使う
	float pushSide(float dx) const { return (dx > 0.0f) ? 1.0f : (dx < 0.0f) ? -1.0f : m_lastSide; }
	// 押し合いの箱どうしの X の食い込み量。CollisionAABB（system）で当たっていなければ 0。
	// 触れているだけ・上下が重なっていない（飛び越え中）ときも 0
	float pushOverlapX() const;
	// ステージ端でこのキャラが動ける範囲。otherSide は相手がどちら側にいるか（右 +1 / 左 -1）
	void  stageLimits(const Character& self, const Character& other, float otherSide, float& lo, float& hi) const;

	// --- 当たり判定の可視化（形を出すだけ。判定そのものはまだ行わない）---
	bool m_showHitbox = true;		// 既定で表示（デバッグタブのチェックで消せる）
	std::unique_ptr<Box> m_hitBox;			// 描画用に使い回す。サイズは毎回設定する
	float m_hitboxAlpha = 1.0f;				// 線の濃さ
	float m_hitboxFillAlpha = 0.3f;			// 中の塗りの濃さ（0 で枠だけ）

	// ボーン2点を囲む長方形を1つ描く（pad は厚みの半分、planeZ は戦う平面の奥行き）
	// 2D格闘として扱うため、箱の奥行きは持たせず planeZ 上に平らに置く
	void drawBoneBox(const Vector3& a, const Vector3& b, float pad, float planeZ, const Color& col);

	// 判定の長方形を並べて描く（やられ判定は緑、攻撃判定は赤）。当たり判定と同じ長方形をそのまま描く
	void drawRects(const std::vector<HurtRect>& rects, float planeZ, const Color& col);

	// 押し合い判定（青）。判定と同じ箱を描く（地上は足元から pushHeight、空中は足首から頭）
	void drawPushbox(const Character& c, const Color& col);


	void drawMotionUI();

	// --- ボタンの技（立ち/しゃがみ × 弱P・強P・弱K・強K に、MoveLibrary の技を割り当てる）---
	// 割り当ては ButtonConfig.json に保存し、起動時に読む。P1・P2 共通
	std::vector<std::string> m_moveFiles;	// MoveLibrary にある技の名前（選ぶ一覧）
	std::string m_buttonStatus;				// 保存・読み込みの結果
	bool loadButtonConfig(std::string* error = nullptr);
	bool saveButtonConfig(std::string* error = nullptr) const;
	void drawButtonMovesUI();

	// モーション編集で技データ・ボタンの割り当てを保存していたら読み直す（毎 F の最初に呼ぶ）。
	// シーンは行き来しても作り直さない（init し直さない）ので、戻ってきたときにここで気づく
	void syncSavedData();
	int m_moveRevision   = 0;	// 最後に読んだときの MoveLibrary::Revision()
	int m_buttonRevision = 0;	// 最後に読んだときの ButtonConfig::Revision()

};

REGISTER_CLASS(FightScene)