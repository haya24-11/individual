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

bool Character::Play(const std::string& name, bool loop)
{
	aiAnimation* a = m_lib ? m_lib->Get(name) : nullptr;
	if (!a || !m_mesh) return false;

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

	// 構えは腰が前後にわずかに揺れるだけなので動かさない（カメラが揺れる原因になる）
	if (applyRootMotion && m_currentName != idleName)
		applyRoot(key);

	m_key = key;
	m_mesh->Update(m_bones, key);
	++m_frame;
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

void Character::DrawShadow()
{
	if (!IsReady()) return;

	Matrix4x4 w = World();
	Renderer::SetWorldMatrix(&w);
	ShaderManager::Get<CShader>("Skin3D")->SetGPU();
	Renderer::GetDeviceContext()->PSSetShader(nullptr, nullptr, 0);	// 色は塗らず、深度だけを書く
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
	case CharState::CrouchGuardEnd:
		if (m_finished) settleCrouch(in);
		break;

	case CharState::Crouch:
	{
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
	if (in.Pressed(BtnAttack)) { enter(CharState::Attack, motions.attack,   false); return true; }
	if (in.DoubleTap(6, f))    { enter(CharState::Step,   motions.stepFwd,  false); return true; }
	if (in.DoubleTap(4, f))    { enter(CharState::Step,   motions.stepBack, false); return true; }

	switch (in.Dir(f))
	{
	case 8: enter(CharState::Jump, motions.jumpUp,   false); return true;
	case 9: enter(CharState::Jump, motions.jumpFwd,  false); return true;
	case 7: enter(CharState::Jump, motions.jumpBack, false); return true;
	case 1: case 2: case 3: enter(CharState::CrouchDown, motions.crouchDown, false); return true;
	}
	return false;
}

void Character::enter(CharState s, const std::string& motion, bool loop)
{
	if (Play(motion, loop)) m_state = s;	// Play が Stand に戻すので、成功したあとで上書きする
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
		if (m_state == CharState::Walk) Play(idleName, true);	// レバーを離したら構えへ
		return;
	}
	// 向きが変わったときだけ切り替える（毎F 呼ぶと、ずっと先頭から再生し直してしまう）
	if (m_state != CharState::Walk || m_currentName != *want)
		enter(CharState::Walk, *want, true);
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
	}
	return "?";
}