#include "InputBuffer.h"
#include <windows.h>
#include <algorithm>
#include "system/CDirectInput.h"

void InputBuffer::Push(const InputFrame& f)
{
	m_frames[m_head] = f;
	m_head = (m_head + 1) % kSize;
}

const InputFrame& InputBuffer::At(int ago) const
{
	ago = std::clamp(ago, 0, kSize - 1);
	return m_frames[(m_head - 1 - ago + kSize * 2) % kSize];
}

bool InputBuffer::Pressed(uint8_t button) const
{
	return (At(0).buttons & button) && !(At(1).buttons & button);
}

int InputBuffer::Dir(int facing, int ago) const
{
	const InputFrame& f = At(ago);
	const int forward = f.x * facing;
	return 5 + forward + f.y * 3;
}

bool InputBuffer::DoubleTap(int dir, int facing, int window) const
{
	// ago F 前が「何も押していない状態から dir に入った瞬間」か
	auto entered = [&](int ago)
		{
			return Dir(facing, ago) == dir && Dir(facing, ago + 1) == 5;
		};

	if (!entered(0)) return false;			// 2 回目を押したその F だけ成立させる

	const int last = std::min(window, kSize - 2);
	for (int ago = 1; ago <= last; ++ago)
		if (entered(ago)) return true;		// window F 以内に 1 回目があった
	return false;
}

InputFrame ReadKeyboard(const KeyBinding& keys)
{
	CDirectInput& in = CDirectInput::GetInstance();

	// 左右（上下）を同時に押したら、打ち消して「なし」になる
	InputFrame f;
	f.x = (int8_t)((in.CheckKeyBuffer(keys.right) ? 1 : 0) - (in.CheckKeyBuffer(keys.left) ? 1 : 0));
	f.y = (int8_t)((in.CheckKeyBuffer(keys.up) ? 1 : 0) - (in.CheckKeyBuffer(keys.down) ? 1 : 0));
	if (in.CheckKeyBuffer(keys.lp)) f.buttons |= BtnLP;
	if (in.CheckKeyBuffer(keys.hp)) f.buttons |= BtnHP;
	if (in.CheckKeyBuffer(keys.lk)) f.buttons |= BtnLK;
	if (in.CheckKeyBuffer(keys.hk)) f.buttons |= BtnHK;
	if (in.CheckKeyBuffer(keys.sp)) f.buttons |= BtnSP;
	return f;
}