#include "ButtonConfig.h"
#include <fstream>
#include <iterator>
#include "../Json.h"

namespace
{
	int s_revision = 0;
}

bool ButtonConfig::Load(MotionSet& set, std::string* error)
{
	std::ifstream ifs(kFile, std::ios::binary);
	if (!ifs) { if (error) *error = "ButtonConfig.json がありません（初期値のまま）"; return false; }

	const std::string text((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
	JsonValue root;
	std::string perr;
	if (!JsonValue::Parse(text, root, &perr)) { if (error) *error = "JSONとして読めません: " + perr; return false; }

	// "stand" / "crouch" は 弱P・強P・弱K・強K・必殺技 の順の配列。
	// 空文字は「割り当てなし」としてそのまま入れる。足りない所（古いファイルの必殺技など）は今のまま
	const auto apply = [&](const JsonValue& arr, bool crouch) {
		for (size_t i = 0; i < arr.Size() && i < (size_t)AtkCount; ++i)
			Slot(set, crouch, (int)i) = arr.At(i).AsString("");
	};
	apply(root["stand"],  false);
	apply(root["crouch"], true);
	return true;
}

bool ButtonConfig::Save(const MotionSet& set, std::string* error)
{
	JsonValue stand  = JsonValue::MakeArray();
	JsonValue crouch = JsonValue::MakeArray();
	for (int i = 0; i < AtkCount; ++i)
	{
		stand.Push(JsonValue(set.standAttack[i]));
		crouch.Push(JsonValue(set.crouchAttack[i]));
	}
	JsonValue root = JsonValue::MakeObject();
	root.Set("version", JsonValue(1));
	root.Set("stand",  stand);		// 弱P・強P・弱K・強K・必殺技 の順
	root.Set("crouch", crouch);

	std::ofstream ofs(kFile, std::ios::binary);
	if (!ofs) { if (error) *error = "ファイルを開けません"; return false; }
	const std::string text = root.Dump(2);
	ofs.write(text.data(), static_cast<std::streamsize>(text.size()));
	if (!ofs) { if (error) *error = "書き込みに失敗しました"; return false; }

	++s_revision;
	return true;
}

void ButtonConfig::CopyMoves(const MotionSet& from, MotionSet& to)
{
	for (int i = 0; i < AtkCount; ++i)
	{
		to.standAttack[i]  = from.standAttack[i];
		to.crouchAttack[i] = from.crouchAttack[i];
	}
}

std::string& ButtonConfig::Slot(MotionSet& set, bool crouch, int button)
{
	return crouch ? set.crouchAttack[button] : set.standAttack[button];
}

const std::string& ButtonConfig::Slot(const MotionSet& set, bool crouch, int button)
{
	return crouch ? set.crouchAttack[button] : set.standAttack[button];
}

const char* ButtonConfig::RowName(bool crouch)
{
	return crouch ? "しゃがみ" : "立ち";
}

const char* ButtonConfig::ButtonName(int button)
{
	static const char* kNames[AtkCount] = { "弱P (U)", "強P (I)", "弱K (J)", "強K (K)", "必殺技 (O)" };
	return (button >= 0 && button < AtkCount) ? kNames[button] : "?";
}

int ButtonConfig::Revision()
{
	return s_revision;
}
