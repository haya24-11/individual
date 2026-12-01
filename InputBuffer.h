#pragma once
#include <array>
#include <cstdint>

enum InputButton :uint8_t
{
	BtnAttack=1<<0,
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

struct KeyBinding { int up, down, left, right, attack; };

InputFrame ReadKeyboard(const KeyBinding& keys);

