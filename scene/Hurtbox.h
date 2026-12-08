#pragma once
#include <functional>
#include <string>
#include <vector>
#include "../system/commontypes.h"
#include "MoveData.h"

// やられ判定の形。いくつかのボーンをまとめて囲む長方形に、余白とずれを足したもの（例：上半身・下半身）。
// 2D 格闘ゲームと同じく、戦う平面（XY）だけで考える。
// キャラ全体で共通（どの技でも同じ形）。対戦画面とモーション編集の両方がこれを使う
struct HurtboxDef
{
	std::string              name;		// 表示名（「上半身」など）
	std::vector<std::string> bones;		// 囲むボーン。今のポーズでこれら全部が入る長方形になる
	float padX = 10.0f;			// 横の余白（片側）
	float padY = 10.0f;			// 縦の余白（片側）
	float offX = 0.0f;			// 中心のずれ。+ がキャラの前方
	float offY = 0.0f;			// 中心のずれ。+ が上
};

// 平面上の長方形（ワールド座標）
struct HurtRect
{
	float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
	float cx() const { return (x0 + x1) * 0.5f; }
	float cy() const { return (y0 + y1) * 0.5f; }
	float w()  const { return x1 - x0; }
	float h()  const { return y1 - y0; }
};

namespace Hurtbox
{
	// 今の形（最初に呼んだときに HurtboxConfig.json を読む。無ければ初期値）
	const std::vector<HurtboxDef>& Defs();

	// 形を書き換える（呼んだら「保存していない変更あり」になる）
	std::vector<HurtboxDef>& Edit();
	bool IsDirty();

	bool Save(std::string* error = nullptr);	// HurtboxConfig.json に書く
	bool Reload(std::string* error = nullptr);	// ファイルから読み直す（変更は捨てる）
	void ResetDefaults();						// 最初の形（コードの初期値）に戻す

	// 囲むボーンとして選べるボーン（モーション編集のチェック欄に出す順）
	const std::vector<std::string>& CandidateBones();

	// ボーン名 → ワールド位置。見つからなければ false
	using BonePosFn = std::function<bool(const std::string&, Vector3&)>;

	// やられ判定 d の長方形。bonePos でボーンの位置を集め、全部を囲んでから余白とずれを足す。
	// scale はキャラの大きさ、facing は +1（右向き）/ -1（左向き）。
	// bare を渡すと、余白・ずれを足す前の「ボーンだけを囲む長方形」も返す（3D 画面でのドラッグ編集用）。
	// ボーンが1本も見つからなければ false
	bool Compute(const HurtboxDef& d, const BonePosFn& bonePos, float scale, float facing,
	             HurtRect& out, HurtRect* bare = nullptr);

	// 攻撃判定 h の長方形。base は基準の位置（ボーンのワールド位置。ボーン無しなら足元）。
	// モーション編集と対戦画面の両方がこれを使う（見た目と判定を同じ式にする）
	HurtRect HitRect(const HitboxKey& h, const Vector3& base, float scale, float facing);

	// ワールド行列からキャラの向きを求める（+1 = +X を向いている）
	float FacingOf(const Matrix4x4& world);
}
