#pragma once
#include <string>
#include "../Character.h"	// MotionSet・AtkCount

// ボタンに割り当てる技（立ち/しゃがみ × 弱P・強P・弱K・強K・必殺技）。ButtonConfig.json に保存する。
// 対戦画面とモーション編集の両方がここを通して読み書きするので、片方で保存した割り当てがもう片方でもそのまま使える
namespace ButtonConfig
{
	constexpr const char* kFile = "ButtonConfig.json";

	// ファイルを読んで set の技名を上書きする（空文字は「割り当てなし」、足りない所は set のまま）。
	// ファイルが無い・読めないときは false を返し、set は変えない
	bool Load(MotionSet& set, std::string* error = nullptr);
	// set の技名（standAttack / crouchAttack）を保存する
	bool Save(const MotionSet& set, std::string* error = nullptr);

	// 技名の表だけを写す（P1 の割り当てを P2 にも入れるときなど）
	void CopyMoves(const MotionSet& from, MotionSet& to);

	// 立ち/しゃがみ・ボタン番号（AttackButton）の欄
	std::string&       Slot(MotionSet& set, bool crouch, int button);
	const std::string& Slot(const MotionSet& set, bool crouch, int button);

	const char* RowName(bool crouch);	// 「立ち」「しゃがみ」
	const char* ButtonName(int button);	// 「弱P (U)」など（P1 のキー付き）

	// Save に成功するたびに増える。シーンは行き来しても作り直さないので、
	// これが変わっていたら「よそで保存された」と分かって読み直せる
	int Revision();
}
