#include "Character.h"
#include <algorithm>
#include "system/CShader.h"
#include "system/renderer.h"
#include "system/meshmanager.h"
#include <cmath>

bool Character::Init(MotionLibrary* lib, const std::string& modelPath, const std::string& texDir)
{
	m_lib = lib;
	m_mesh = std::make_unique<CAnimationMeshBlender>();
	m_mesh->Load(modelPath, texDir);
	m_mesh->SetLockRootXZ(true);	// 見た目はその場再生（移動は段階4のルートモーションで行う）
	m_bones.Create();
	return Play(idleName, true);
}

bool Character::Play(const std::string& name, bool loop, int blendFrames)
{
	aiAnimation* a = m_lib ? m_lib->Get(name) : nullptr;
	if (!a || !m_mesh) return false;

	// ブレンド：切り替える前のモーションと、今表示しているキーを覚えておく
	if (blendFrames > 0 && m_current)
	{
		m_blendFrom    = m_current;
		m_blendFromKey = m_key;
		m_blendTotal   = blendFrames;
		m_blendLeft    = blendFrames;
	}
	else
	{
		m_blendLeft = 0;	// 混ぜずにすぐ切り替える
	}

	m_current = a;
	m_currentName = name;
	m_keys = MotionLibrary::CountKeys(a);
	m_clipBegin = 0;						// モーション全体を等速で（技データで出すときは PlayMove が上書きする）
	m_clipEnd   = std::max(m_keys - 1, 0);
	m_speed     = 1.0f;
	m_moveName  = name;
	m_loop = loop;
	m_frame = 0;
	m_rootValid = false;	// 切り替えた瞬間に飛ばないよう、差分を取り直す
	m_finished = false;
	m_hitUsed = false;			// 新しい動き（技）はまた当てられる
	m_state = CharState::Stand;	// 外から直接再生したときは「立ち」扱いにする（enter はこの後で上書きする）
	m_mesh->SetCurentAnimation(a);
	return true;
}

bool Character::PlayMove(const std::string& name, bool loop, int blendFrames)
{
	const MoveData* move = moveData(name);
	if (!move) return Play(name, loop, blendFrames);	// 技データが無い：同じ名前のモーションをそのまま

	if (!Play(move->motion, loop, blendFrames)) return false;
	// 技データの「使う範囲」と「速度」で再生する（モーション編集と同じ数え方）
	const int last = std::max(m_keys - 1, 0);
	m_clipBegin = std::clamp(move->clipBegin, 0, last);
	m_clipEnd   = (move->clipEnd < 0) ? last : std::clamp(move->clipEnd, m_clipBegin, last);
	m_speed     = (move->speed > 0.0f) ? move->speed : 1.0f;
	m_moveName  = name;
	return true;
}

void Character::Update()
{
	if (!IsReady()) return;

	// 1F で進むキー数（等速なら 60F で 30 キー＝0.5）。表示するキー = 範囲の先頭 + (int)(F × これ)。
	// モーション編集の MoveData::KeyAtFrame と同じ数え方なので、Update 後の Frame() が技の何 F 目かと一致する
	const float keysPerFrame = (float)kKeysPerSec * m_speed / (float)kGameFps;
	const int   span = std::max(m_clipEnd - m_clipBegin, 0);
	int step = (int)(m_frame * keysPerFrame);

	if (step > span)
	{
		if (m_loop) { m_frame = 0; step = 0; m_rootValid = false; }	// 折り返しの大きな差分は捨てる
		else        { step = span; m_finished = true; }				// 最後のキーで止める。次の動きは Control が決める
	}

	// 1 回再生は、最後のキーを表示し終わる F で終わりにする（等速なら全体 = キー数 × 2F。15 キーなら 30F）。
	// 次の F の Control で次の動きへ移る
	if (!m_loop && (int)((m_frame + 1) * keysPerFrame) > span) m_finished = true;

	int key = m_clipBegin + step;	// CAnimationMesh::Update が int& で受けるので const にしない

	// 構えは腰が前後にわずかに揺れるだけなので動かさない（カメラが揺れる原因になる）
	// 歩きはアニメの腰の動きを使わず、決めた速さで一定に動かす（アニメは見た目だけ）
	if (m_state == CharState::Walk)
		applyWalk();
	else if (applyRootMotion && m_currentName != idleName)
		applyRoot(key);

	m_key = key;
	if (m_blendLeft > 0 && m_blendFrom)
	{
		// 混ぜる割合は F ごとに少しずつ新しいモーションへ寄せる（4F なら 0.2 → 0.4 → 0.6 → 0.8、その次の F から 1.0）
		const float rate = 1.0f - (float)m_blendLeft / (float)(m_blendTotal + 1);
		m_mesh->UpdateCrossFade(m_bones, m_blendFrom, m_blendFromKey, m_current, key, rate);
		--m_blendLeft;
	}
	else
	{
		m_mesh->Update(m_bones, key);
	}
	++m_frame;
}

void Character::applyWalk()
{
	// 前（相手の方向）は、モデルの -Z を向きで回したもの（読み込みで左手系に変換しているので、モデルの前は -Z）。
	// 回し方はルートモーションと同じ
	const Vector3 fwd   = Vector3::TransformNormal(Vector3(0.0f, 0.0f, -1.0f), Matrix4x4::CreateRotationY(faceY));
	const float   speed = (m_walkDir > 0) ? walkFwdSpeed : -walkBackSpeed;
	pos += fwd * speed;
}

void Character::applyRoot(int key)
{
	float rx = 0.0f, rz = 0.0f;
	if (!m_mesh->GetRootXZ(key, rx, rz)) return;

	// 1キーで進む量はジャンプでも 10 程度。これを大きく超える差分は食い違いなので捨てる
	const float dx = rx - m_rootPrevX;
	const float dz = rz - m_rootPrevZ;
	const bool  sane = (fabsf(dx) < 50.0f && fabsf(dz) < 50.0f);

	if (m_rootValid && sane)
	{
		// モデル空間の差分を、描画と同じ拡大率・向きでワールドへ移す
		Vector3 local(dx * scale, 0.0f, dz * scale);
		pos += Vector3::TransformNormal(local, Matrix4x4::CreateRotationY(faceY));
	}
	m_rootPrevX = rx;
	m_rootPrevZ = rz;
	m_rootValid = true;
}

void Character::PushRangeY(float& bottom, float& top) const
{
	bottom = pos.y;
	top    = pos.y + pushHeight * scale;
	if (!IsAirborne() || !m_mesh) return;

	// 空中：pos.y は地面のまま（高さはアニメの腰の上下）なので、骨から実際の高さを取る
	const Matrix4x4 w = World();
	Vector3 lf, rf, head;
	if (!m_mesh->GetBonePosition("mixamorig:LeftFoot",  lf) ||
		!m_mesh->GetBonePosition("mixamorig:RightFoot", rf) ||
		!m_mesh->GetBonePosition("mixamorig:Head",      head)) return;
	bottom = std::min(Vector3::Transform(lf, w).y, Vector3::Transform(rf, w).y);
	top    = Vector3::Transform(head, w).y;
}

GM31::GE::Collision::BoundingBoxAABB Character::PushBox() const
{
	float bottom, top;
	PushRangeY(bottom, top);
	const float half = PushHalf();

	GM31::GE::Collision::BoundingBoxAABB box{};
	box.min = Vector3(pos.x - half, bottom, -kBoxHalfZ);
	box.max = Vector3(pos.x + half, top,     kBoxHalfZ);
	return box;
}

Matrix4x4 Character::World() const
{
	return Matrix4x4::CreateScale(scale)
		* Matrix4x4::CreateRotationY(faceY)
		* Matrix4x4::CreateTranslation(pos);
}

void Character::Draw()
{
	if (!IsReady()) return;

	Matrix4x4 w = World();
	Renderer::SetWorldMatrix(&w);
	ShaderManager::Get<CShader>("Skin3D")->SetGPU();
	m_bones.Update();
	m_bones.SetGPU();
	m_mesh->Draw();
}

void Character::Control(const InputBuffer& in)
{
	// ガードは「後ろ（立ち 4・しゃがみ 1）を入れているときに攻撃が当たった」ときだけ。当たり判定のときに見るので、ここで覚えておく
	m_guardDir = in.Dir(Facing());

	switch (m_state)
	{
	case CharState::Stand:
	case CharState::Walk:
		if (m_finished) Play(idleName, true);	// UI から1回再生したものが終わったら構えへ
		if (!tryStartMove(in)) updateWalk(in);	// 技・ステップ・ジャンプ・しゃがみが無ければ歩き
		break;

	case CharState::Step:
	case CharState::Jump:
	case CharState::Attack:
		// 動いている間は入力を受け付けない。終わったら構えへ戻る
		if (m_finished) Play(idleName, true);
		break;


	case CharState::CrouchDown:
		// しゃがみ始めの途中でも攻撃は受け付ける（しゃがみきる前の姿勢から 2F 混ぜてつなぐ）
		if (const int atk = pressedAttack(in); atk >= 0) { enterMove(CharState::CrouchAttack, motions.crouchAttack[atk], kBlendCrouchAttack); break; }
		if (m_finished) settleCrouch(in);
		break;

	case CharState::CrouchGuardEnd:
	case CharState::CrouchAttack:
		// 終わったら、レバーに合わせてガード・しゃがみ・立ち上がりへ
		if (m_finished) settleCrouch(in);
		break;

	case CharState::Crouch:
	{
		// しゃがみ中の攻撃：押したボタンのしゃがみ技。最初の形がしゃがみ中と同じなので混ぜなくてよい
		if (const int atk = pressedAttack(in); atk >= 0) { enterMove(CharState::CrouchAttack, motions.crouchAttack[atk]); break; }
		// 1（後ろ下）でもしゃがみのまま。ガードの形になるのは攻撃が当たったときだけ（Guard）
		const int d = in.Dir(Facing());
		if (d != 1 && d != 2 && d != 3) enter(CharState::CrouchUp, motions.crouchUp, false);	// 下を離したら立つ
		break;
	}

	case CharState::CrouchGuard:
		// ガードのモーションが終わるまで動けない。終わったらガードの形からしゃがみへ戻す
		if (m_finished) enter(CharState::CrouchGuardEnd, motions.guardEnd, false);
		break;

	case CharState::CrouchUp:
		if (m_finished) Play(idleName, true);
		break;

	case CharState::StandGuard:
		// ガードのモーションが終わるまで動けない。最後のキーが構えと同じ形なので、混ぜずに構えへ戻す
		if (m_finished) Play(idleName, true);
		break;

	case CharState::Hit:
		// のけぞっている間は動けない。立ちやられは最後のキーが構えと同じ形なので、混ぜずに構えへ戻す
		if (m_finished) Play(idleName, true);
		break;
	}
}

void Character::TakeHit(const std::string& motion)
{
	// 判定が決めたやられを再生する。指定が無い・モーションが見つからないときは既定の立ちやられ
	if (!motion.empty() && Play(motion, false)) { m_state = CharState::Hit; return; }	// Play は状態を Stand にするので後で上書き
	enter(CharState::Hit, motions.hitStand, false);
}

bool Character::IsCrouching() const
{
	return m_state == CharState::CrouchDown || m_state == CharState::Crouch ||
	       m_state == CharState::CrouchGuard || m_state == CharState::CrouchGuardEnd;
}

bool Character::CanGuard() const
{
	// しゃがみ（しゃがみ始め・ガード中・ガードから戻る途中も含む）は 1、
	// 立ち（構え・歩き・立ちガード中）は 4。攻撃中・やられ中・ジャンプ中・ステップ中・立ち上がり中はガードできない
	if (IsCrouching()) return m_guardDir == 1;
	const bool standing = m_state == CharState::Stand || m_state == CharState::Walk || m_state == CharState::StandGuard;
	return standing && m_guardDir == 4;
}

void Character::Guard()
{
	// 今の形からガードの形へ少し混ぜる。ガード中にもう一度受けたら先頭から（連続ガード）
	// Play は状態を Stand にするので、成功したあとで上書きする
	if (IsCrouching())
	{
		if (Play(motions.guardHit, false, kBlendGuard)) { m_state = CharState::CrouchGuard; return; }
	}
	else
	{
		if (Play(motions.standGuardHit, false, kBlendGuard)) { m_state = CharState::StandGuard; return; }
	}
	TakeHit();	// ガードのモーションが無ければ、やられにしておく
}

const MoveData* Character::moveData(const std::string& name) const
{
	auto it = m_moveCache.find(name);
	if (it == m_moveCache.end())
	{
		// 初めての技：ファイルを読む。無ければ nullptr を覚えておく（判定の無い技）
		auto move = std::make_unique<MoveData>();
		if (!MoveLibrary::Load(name, *move)) move.reset();
		it = m_moveCache.emplace(name, std::move(move)).first;
	}
	return it->second.get();
}

void Character::HitRects(std::vector<HurtRect>& out, std::vector<const HitboxKey*>* keys) const
{
	out.clear();
	if (keys) keys->clear();
	if (!IsReady() || !IsAttacking()) return;

	const MoveData* move = moveData(m_moveName);	// 出した技の名前で探す（素材モーションの名前ではない）
	if (!move) return;

	// Update の後の Frame() が技の何 F 目か（1 始まり）。表示しているキーは技データの KeyAtFrame と同じ数え方
	const int f = m_frame;
	const Matrix4x4 w = World();
	const float facing = (float)Facing();
	for (const HitboxKey& h : move->hitboxes)
	{
		if (f < h.begin || f > h.end) continue;

		// 基準：ボーンに付けていればその関節、無ければ足元
		Vector3 base = pos;
		Vector3 bone;
		if (!h.bone.empty() && m_mesh->GetBonePosition(h.bone, bone))
			base = Vector3::Transform(bone, w);
		out.push_back(Hurtbox::HitRect(h, base, scale, facing));
		if (keys) keys->push_back(&h);
	}
}

void Character::HurtRects(std::vector<HurtRect>& out) const
{
	out.clear();
	if (!IsReady()) return;

	const Matrix4x4 w = World();
	const float facing = Hurtbox::FacingOf(w);	// 向きで「前方へのずれ」の向きが変わる
	// ボーンの位置はモデル空間 → ワールド（描画と同じ行列を通す）
	const auto bonePos = [&](const std::string& name, Vector3& p) {
		if (!m_mesh->GetBonePosition(name, p)) return false;
		p = Vector3::Transform(p, w);
		return true;
	};
	for (const HurtboxDef& d : Hurtbox::Defs())
	{
		HurtRect r;
		if (Hurtbox::Compute(d, bonePos, scale, facing, r)) out.push_back(r);
	}
}

bool Character::tryStartMove(const InputBuffer& in)
{
	const int f = Facing();

	// 優先順：攻撃 → ステップ → ジャンプ
	if (const int atk = pressedAttack(in); atk >= 0)
	{
		// 下（1・2・3）を入れながらなら、立ちからでもすぐしゃがみ攻撃。腰の高さが違うので 2F だけ混ぜる
		const int d = in.Dir(f);
		if (d == 1 || d == 2 || d == 3) { enterMove(CharState::CrouchAttack, motions.crouchAttack[atk], kBlendCrouchAttack); return true; }
		enterMove(CharState::Attack, motions.standAttack[atk]);
		return true;
	}
	// 攻撃は混ぜない（0F）。構え・歩きから移る動きは kBlendMove F 混ぜる（歩きの途中の足の位置から、すっと移る）
	if (in.DoubleTap(6, f))    { enter(CharState::Step,   motions.stepFwd,  false, kBlendMove); return true; }
	if (in.DoubleTap(4, f))    { enter(CharState::Step,   motions.stepBack, false, kBlendMove); return true; }

	switch (in.Dir(f))
	{
	case 8: enter(CharState::Jump, motions.jumpUp,   false, kBlendMove); return true;
	case 9: enter(CharState::Jump, motions.jumpFwd,  false, kBlendMove); return true;
	case 7: enter(CharState::Jump, motions.jumpBack, false, kBlendMove); return true;
	case 1: case 2: case 3: enter(CharState::CrouchDown, motions.crouchDown, false, kBlendMove); return true;
	}
	return false;
}

int Character::pressedAttack(const InputBuffer& in)
{
	// 同時押しは強い技を優先する（強K → 強P → 弱K → 弱P）
	if (in.Pressed(BtnHK)) return AtkHK;
	if (in.Pressed(BtnHP)) return AtkHP;
	if (in.Pressed(BtnLK)) return AtkLK;
	if (in.Pressed(BtnLP)) return AtkLP;
	return -1;
}

void Character::enter(CharState s, const std::string& motion, bool loop, int blendFrames)
{
	if (Play(motion, loop, blendFrames)) m_state = s;	// Play が Stand に戻すので、成功したあとで上書きする
}

void Character::enterMove(CharState s, const std::string& move, int blendFrames)
{
	if (PlayMove(move, false, blendFrames)) m_state = s;	// PlayMove（Play）が Stand に戻すので、成功したあとで上書きする
}

void Character::settleCrouch(const InputBuffer& in)
{
	// 1（後ろ下）もしゃがみ。ガードは攻撃が当たったときだけ
	const int d = in.Dir(Facing());
	if (d == 1 || d == 2 || d == 3) enter(CharState::Crouch, motions.crouch, true);
	else                            enter(CharState::CrouchUp, motions.crouchUp, false);
}

void Character::updateWalk(const InputBuffer& in)
{
	const int d = in.Dir(Facing());
	const std::string* want = nullptr;
	if (d == 6)      want = &motions.walkFwd;
	else if (d == 4) want = &motions.walkBack;

	if (!want)
	{
		if (m_state == CharState::Walk) Play(idleName, true, kBlendMove);	// レバーを離したら構えへ（足をすっと戻す）
		return;
	}
	m_walkDir = (d == 6) ? 1 : -1;	// 動かす向き（applyWalk が使う）

	// 向きが変わったときだけ切り替える（毎F 呼ぶと、ずっと先頭から再生し直してしまう）
	if (m_state != CharState::Walk || m_currentName != *want)
		enter(CharState::Walk, *want, true, kBlendMove);	// 歩き出し・前後の切り替えも混ぜる
}

const char* Character::StateName(CharState s)
{
	switch (s)
	{
	case CharState::Stand:  return "立ち";
	case CharState::Walk:           return "歩き";
	case CharState::Step:   return "ステップ";
	case CharState::Jump:   return "ジャンプ";
	case CharState::Attack: return "攻撃";
	case CharState::CrouchDown:     return "しゃがみ始め";
	case CharState::Crouch:         return "しゃがみ";
	case CharState::CrouchUp:       return "立ち上がり";
	case CharState::CrouchGuard:    return "しゃがみガード";
	case CharState::CrouchGuardEnd: return "ガード解除";
	case CharState::CrouchAttack:   return "しゃがみ攻撃";
	case CharState::Hit:            return "やられ";
	case CharState::StandGuard:     return "立ちガード";
	}
	return "?";
}