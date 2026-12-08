#include "Hurtbox.h"
#include "../Json.h"
#include <algorithm>
#include <fstream>
#include <iterator>

namespace
{
	const char* kFile = "HurtboxConfig.json";

	// 最初の形：上半身と下半身の2つ。
	// 上半身＝背骨〜頭と両腕（パンチで伸ばした腕も殴られる）。下半身＝腰〜つま先
	std::vector<HurtboxDef> Defaults()
	{
		HurtboxDef upper;
		upper.name  = "上半身";
		upper.bones = {
			"mixamorig:Spine", "mixamorig:Spine2", "mixamorig:Neck", "mixamorig:Head",
			"mixamorig:RightArm", "mixamorig:RightForeArm", "mixamorig:RightHand",
			"mixamorig:LeftArm",  "mixamorig:LeftForeArm",  "mixamorig:LeftHand",
		};
		// Head ボーンは頭の付け根にある（HeadTop_End はアニメーションが無く、位置が Head と同じになるので使えない）。
		// 縦の余白を大きめにして上へずらし、頭のてっぺん（Head の約 22 上）まで入れる。下端は腰の少し上
		upper.padX = 8.0f;
		upper.padY = 14.0f;
		upper.offY = 8.0f;

		HurtboxDef lower;
		lower.name  = "下半身";
		lower.bones = {
			"mixamorig:Hips",
			"mixamorig:RightUpLeg", "mixamorig:RightLeg", "mixamorig:RightFoot", "mixamorig:RightToeBase",
			"mixamorig:LeftUpLeg",  "mixamorig:LeftLeg",  "mixamorig:LeftFoot",  "mixamorig:LeftToeBase",
		};
		lower.padX = 8.0f;
		lower.padY = 6.0f;

		return { upper, lower };
	}

	std::vector<HurtboxDef> g_defs;
	bool g_loaded = false;
	bool g_dirty  = false;

	bool LoadFile(std::vector<HurtboxDef>& out, std::string* error)
	{
		std::ifstream ifs(kFile, std::ios::binary);
		if (!ifs) { if (error) *error = "ファイルがありません（初期値を使います）"; return false; }

		const std::string text((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
		JsonValue root;
		std::string perr;
		if (!JsonValue::Parse(text, root, &perr)) { if (error) *error = "JSONとして読めません: " + perr; return false; }

		std::vector<HurtboxDef> defs;
		const JsonValue& arr = root["boxes"];
		for (size_t i = 0; i < arr.Size(); ++i)
		{
			const JsonValue& o = arr.At(i);
			HurtboxDef d;
			d.name = o["name"].AsString("");
			const JsonValue& bones = o["bones"];
			for (size_t k = 0; k < bones.Size(); ++k)
			{
				const std::string b = bones.At(k).AsString("");
				if (!b.empty()) d.bones.push_back(b);
			}
			// 前の形式（ボーン2本 from / to）のファイルも読めるようにする
			if (d.bones.empty())
			{
				const std::string from = o["from"].AsString("");
				const std::string to   = o["to"].AsString("");
				if (!from.empty()) d.bones.push_back(from);
				if (!to.empty())   d.bones.push_back(to);
			}
			d.padX = o["padX"].AsFloat(d.padX);
			d.padY = o["padY"].AsFloat(d.padY);
			d.offX = o["offX"].AsFloat(d.offX);
			d.offY = o["offY"].AsFloat(d.offY);
			if (!d.bones.empty()) defs.push_back(d);
		}
		if (defs.empty()) { if (error) *error = "箱が1つもありません"; return false; }
		out = std::move(defs);
		return true;
	}

	void EnsureLoaded()
	{
		if (g_loaded) return;
		g_loaded = true;
		if (!LoadFile(g_defs, nullptr)) g_defs = Defaults();
	}
}

const std::vector<HurtboxDef>& Hurtbox::Defs()
{
	EnsureLoaded();
	return g_defs;
}

std::vector<HurtboxDef>& Hurtbox::Edit()
{
	EnsureLoaded();
	g_dirty = true;
	return g_defs;
}

bool Hurtbox::IsDirty() { return g_dirty; }

bool Hurtbox::Save(std::string* error)
{
	EnsureLoaded();

	JsonValue arr = JsonValue::MakeArray();
	for (const HurtboxDef& d : g_defs)
	{
		JsonValue bones = JsonValue::MakeArray();
		for (const std::string& b : d.bones) bones.Push(JsonValue(b));

		JsonValue o = JsonValue::MakeObject();
		o.Set("name",  JsonValue(d.name));
		o.Set("bones", bones);
		o.Set("padX", JsonValue(d.padX));
		o.Set("padY", JsonValue(d.padY));
		o.Set("offX", JsonValue(d.offX));
		o.Set("offY", JsonValue(d.offY));
		arr.Push(o);
	}
	JsonValue root = JsonValue::MakeObject();
	root.Set("version", JsonValue(2));	// 2 = ボーンを何本でも囲める形（1 は from / to の2本）
	root.Set("boxes", arr);

	std::ofstream ofs(kFile, std::ios::binary);
	if (!ofs) { if (error) *error = "ファイルを開けません"; return false; }
	const std::string text = root.Dump(2);
	ofs.write(text.data(), static_cast<std::streamsize>(text.size()));
	if (!ofs) { if (error) *error = "書き込みに失敗しました"; return false; }

	g_dirty = false;
	return true;
}

bool Hurtbox::Reload(std::string* error)
{
	std::vector<HurtboxDef> defs;
	if (!LoadFile(defs, error)) return false;
	g_defs   = std::move(defs);
	g_loaded = true;
	g_dirty  = false;
	return true;
}

void Hurtbox::ResetDefaults()
{
	g_defs   = Defaults();
	g_loaded = true;
	g_dirty  = true;
}

const std::vector<std::string>& Hurtbox::CandidateBones()
{
	static const std::vector<std::string> list = {
		"mixamorig:Hips", "mixamorig:Spine", "mixamorig:Spine1", "mixamorig:Spine2",
		"mixamorig:Neck", "mixamorig:Head",
		"mixamorig:RightShoulder", "mixamorig:RightArm", "mixamorig:RightForeArm", "mixamorig:RightHand",
		"mixamorig:LeftShoulder",  "mixamorig:LeftArm",  "mixamorig:LeftForeArm",  "mixamorig:LeftHand",
		"mixamorig:RightUpLeg", "mixamorig:RightLeg", "mixamorig:RightFoot", "mixamorig:RightToeBase",
		"mixamorig:LeftUpLeg",  "mixamorig:LeftLeg",  "mixamorig:LeftFoot",  "mixamorig:LeftToeBase",
	};
	return list;
}

bool Hurtbox::Compute(const HurtboxDef& d, const BonePosFn& bonePos, float scale, float facing,
                      HurtRect& out, HurtRect* bare)
{
	// ボーン全部が入る長方形（見つからないボーンは飛ばす）
	HurtRect b;
	bool any = false;
	for (const std::string& name : d.bones)
	{
		Vector3 p;
		if (!bonePos(name, p)) continue;
		if (!any) { b.x0 = b.x1 = p.x; b.y0 = b.y1 = p.y; any = true; continue; }
		b.x0 = std::min(b.x0, p.x); b.x1 = std::max(b.x1, p.x);
		b.y0 = std::min(b.y0, p.y); b.y1 = std::max(b.y1, p.y);
	}
	if (!any) return false;
	if (bare) *bare = b;

	HurtRect r;
	r.x0 = b.x0 - d.padX * scale;
	r.x1 = b.x1 + d.padX * scale;
	r.y0 = b.y0 - d.padY * scale;
	r.y1 = b.y1 + d.padY * scale;

	const float ox = d.offX * scale * facing;
	const float oy = d.offY * scale;
	r.x0 += ox; r.x1 += ox;
	r.y0 += oy; r.y1 += oy;

	// 余白をマイナスにしすぎて裏返ったときは、幅 0 の線にしておく
	if (r.x1 < r.x0) r.x0 = r.x1 = r.cx();
	if (r.y1 < r.y0) r.y0 = r.y1 = r.cy();
	out = r;
	return true;
}

HurtRect Hurtbox::HitRect(const HitboxKey& h, const Vector3& base, float scale, float facing)
{
	// offX は「キャラの前方」が +。左向きなら左へずらす
	const float cx = base.x + h.offX * scale * facing;
	const float cy = base.y + h.offY * scale;
	const float hw = h.w * scale * 0.5f;
	const float hh = h.h * scale * 0.5f;

	HurtRect r;
	r.x0 = cx - hw; r.x1 = cx + hw;
	r.y0 = cy - hh; r.y1 = cy + hh;
	return r;
}

float Hurtbox::FacingOf(const Matrix4x4& world)
{
	// モデルの正面はモデル空間の -Z（FBX を左手系に直したあと）。それがワールドでどちらを向くか
	const Vector3 fwd = Vector3::TransformNormal(Vector3(0.0f, 0.0f, -1.0f), world);
	return (fwd.x >= 0.0f) ? 1.0f : -1.0f;
}
