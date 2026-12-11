#pragma once
#include <array>
#include <cstdint>

// 攻撃ボタン。上段（U・I）がパンチ、下段（J・K）がキック、O が必殺技
enum InputButton :uint8_t
{
	BtnLP = 1 << 0,		// 弱パンチ（U）
	BtnHP = 1 << 1,		// 強パンチ（I）
	BtnLK = 1 << 2,		// 弱キック（J）
	BtnHK = 1 << 3,		// 強キック（K）
	BtnSP = 1 << 4,		// 必殺技（O）
};

struct InputFrame
{
	int8_t x = 0;
	int8_t y = 0;
	uint8_t buttons = 0;
};

class InputBuffer
{
public:
	void Push(const InputFrame& f);
	const InputFrame& At(int ago = 0)const;

	bool Pressed(uint8_t button) const;
	int Dir(int facing, int ago = 0)const;
	bool DoubleTap(int dir, int facing, int window = 12)const;


private:
	static constexpr int kSize = 60;
	std::array<InputFrame, kSize> m_frames{};
	int m_head = 0;

};

// 上・下・左・右・弱P・強P・弱K・強K・必殺技 に割り当てる DIK_ キー
struct KeyBinding { int up, down, left, right, lp, hp, lk, hk, sp; };

InputFrame ReadKeyboard(const KeyBinding& keys);

