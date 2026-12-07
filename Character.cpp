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
	m_loop = loop;
	m_frame = 0;
	m_rootValid = false;	// 切り替えた瞬間に飛ばないよう、差分を取り直す
	m_finished = false;
	m_state = CharState::Stand;	// 外から直接再生したときは「立ち」扱いにする（enter はこの後で上書きする）
	m_mesh->SetCurentAnimation(a);
	return true;
}

void Character::Update()
{
	if (!IsReady()) return;

	const int last = std::max(m_keys - 1, 0);
	int key = m_frame * kKeysPerSec / kGameFps;	// 60F で 30キー進む

	if (key > last)
	{
		if (m_loop) { m_frame = 0; key = 0; m_rootValid = false; }	// 折り返しの大きな差分は捨てる
		else        { key = last; m_finished = true; }				// 最後のキーで止める。次の動きは Control が決める
	}

	// 1 回再生は、最後のキーを 2F 表示し終わる F で終わりにする（全体 = キー数 × 2F。15 キーなら 30F）。
	// 次の F の Control で次の動きへ移る
	if (!m_loop && (m_frame + 1) * kKeysPerSec / kGameFps > last) m_finished = true;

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
		if (const int atk = pressedAttack(in); atk >= 0) { enter(CharState::CrouchAttack, motions.crouchAttack[atk], false, kBlendCrouchAttack); break; }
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
		if (const int atk = pressedAttack(in); atk >= 0) { enter(CharState::CrouchAttack, motions.crouchAttack[atk], false); break; }
		const int d = in.Dir(Facing());
		if (d == 1)                enter(CharState::CrouchGuard, motions.guard, false);	// 後ろ下でガード
		else if (d != 2 && d != 3) enter(CharState::CrouchUp, motions.crouchUp, false);	// 下を離したら立つ
		break;
	}

	case CharState::CrouchGuard:
		// 最後のキーで止まっている間がガード中。1 を離したらやめる
		if (in.Dir(Facing()) != 1) enter(CharState::CrouchGuardEnd, motions.guardEnd, false);
		break;

	case CharState::CrouchUp:
		if (m_finished) Play(idleName, true);
		break;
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
		if (d == 1 || d == 2 || d == 3) { enter(CharState::CrouchAttack, motions.crouchAttack[atk], false, kBlendCrouchAttack); return true; }
		enter(CharState::Attack, motions.standAttack[atk], false);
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

void Character::settleCrouch(const InputBuffer& in)
{
	const int d = in.Dir(Facing());
	if (d == 1)                enter(CharState::CrouchGuard, motions.guard, false);
	else if (d == 2 || d == 3) enter(CharState::Crouch, motions.crouch, true);
	else                       enter(CharState::CrouchUp, motions.crouchUp, false);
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
	}
	return "?";
}