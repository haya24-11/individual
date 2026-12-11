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
	m_stunLeft = -1;			// 硬直の指定は、TakeHit・Guard がこの後で入れ直す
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

	// やられ判定に使う立ち・しゃがみの形（最初の 1 回と、構えを変えたときに取り直す）
	if (m_refStandName != idleName || m_refCrouchName != motions.crouch) captureRefPoses();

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
	m_hurtBlend = (m_blendLeft > 0 && m_blendFrom);
	if (m_hurtBlend)
	{
		// 状態は切り替えた F で変わっていて、混ぜるのは見た目だけ。やられ判定は混ぜる前の新しいモーションの形で作る
		int pureKey = key;
		m_mesh->Update(m_bones, pureKey);
		captureBones(m_blendPose);
		// 混ぜる割合は F ごとに少しずつ新しいモーションへ寄せる（4F なら 0.2 → 0.4 → 0.6 → 0.8、その次の F から 1.0）
		const float rate = 1.0f - (float)m_blendLeft / (float)(m_blendTotal + 1);
		m_mesh->UpdateCrossFade(m_bones, m_blendFrom, m_blendFromKey, m_current, key, rate);
		--m_blendLeft;
	}
	else
	{
		m_mesh->Update(m_bones, key);
	}
	if (m_stunLeft > 0) --m_stunLeft;	// 硬直は表示した F の数だけ減る（技の全体 F と同じ数え方）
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


	case CharState::CrouchGuardEnd:
	case CharState::CrouchAttack:
		// 終わったら、レバーに合わせてガード・しゃがみ・立ち上がりへ
		if (m_finished) settleCrouch(in);
		break;

	case CharState::CrouchDown:
	case CharState::Crouch:
	{
		// しゃがみかどうかは毎 F のレバーで決める。しゃがみ始めの途中でも、下を離したその F から立ち
		const int d = in.Dir(Facing());
		if (d != 1 && d != 2 && d != 3) { standUp(in); break; }
		// しゃがみ中の攻撃：押したボタンのしゃがみ技。しゃがみ中は最初の形が同じなので混ぜない。
		// しゃがみ始めの途中なら、しゃがみきる前の形から 2F 混ぜてつなぐ
		if (const int atk = pressedAttack(in); atk >= 0)
		{
			enterMove(CharState::CrouchAttack, motions.crouchAttack[atk], (m_state == CharState::CrouchDown) ? kBlendCrouchAttack : 0);
			break;
		}
		// 1（後ろ下）でもしゃがみのまま。ガードの形になるのは攻撃が当たったときだけ（Guard）
		if (m_state == CharState::CrouchDown && m_finished) enter(CharState::Crouch, motions.crouch, true);
		break;
	}

	case CharState::CrouchGuard:
		// ガード硬直を指定した技：その F 数が切れたら、すぐしゃがみ（レバー次第で立ち上がり）へ。モーションの途中なら混ぜる
		if (m_stunLeft >= 0) { if (stunOver()) settleCrouch(in, m_finished ? 0 : kBlendGuard); break; }
		// 指定なし：ガードのモーションが終わるまで動けない。終わったらガードの形からしゃがみへ戻す
		if (m_finished) enter(CharState::CrouchGuardEnd, motions.guardEnd, false);
		break;

	case CharState::CrouchUp:
		// 立ち上がりは見た目だけ。状態は「立ち」なので、技・ステップ・ジャンプ・しゃがみ直し・歩き（後ろ歩き＝ガード）をすぐ受け付ける
		if (tryStartMove(in)) break;
		updateWalk(in);
		if (m_state == CharState::CrouchUp && m_finished) Play(idleName, true);
		break;

	case CharState::StandGuard:
	case CharState::Hit:
		// 硬直（指定が無ければモーションの長さ）が切れるまで動けない。
		// モーションを最後まで見せたなら、最後のキーが構えと同じ形なので混ぜずに構えへ。
		// 硬直がモーションより短く途中で抜けるときは、今の形から混ぜる。長いときは最後の形で止まって待つ
		if (stunOver()) Play(idleName, true, m_finished ? 0 : kBlendMove);
		break;
	}
}

void Character::TakeHit(const std::string& motion, int hitstun)
{
	// 浮くやられの途中：どの技が当たっても浮くやられのまま（先頭に戻すと地上の構えへ飛んでしまうため）
	if (m_state == CharState::Hit && rejuggle()) return;

	// 判定が決めたやられを再生する。指定が無い・モーションが見つからないときは既定の立ちやられ
	m_juggle = 0;	// 新しく浮かせたら、浮き直しの回数を数え直す
	if (!motion.empty() && Play(motion, false)) m_state = CharState::Hit;	// Play は状態を Stand にするので後で上書き
	else enter(CharState::Hit, motions.hitStand, false);
	if (m_state != CharState::Hit) return;	// やられのモーションが無かった

	// ヒット硬直。浮くやられは途中で構えに戻すと宙に立ってしまうので、指定があってもモーションの最後（起き上がり）まで
	setStun(airProfile(m_current).air ? 0 : hitstun);
}

bool Character::rejuggle()
{
	const AirProfile& air = airProfile(m_current);
	if (!air.air || air.hipsY.empty()) return false;	// 浮くやられではない（立ちやられ）：いつもどおり先頭から

	// 上がっている途中・浮き直しの回数切れ：モーションは変えずに続きを流す
	const int last = (int)air.hipsY.size() - 1;
	const int now  = std::clamp(m_key, 0, last);
	if (now <= air.apex || m_juggle >= kMaxJuggle) return true;

	// 落ちている途中：上がっている途中（先頭〜頂点）で、今の腰の高さにいちばん近いキーへ巻き戻す。
	// 高さがそろうので位置は飛ばず、そこからもう一度浮き上がる
	const float y = air.hipsY[now];
	int best = air.apex;
	for (int k = 0; k <= air.apex; ++k)
		if (fabsf(air.hipsY[k] - y) < fabsf(air.hipsY[best] - y)) best = k;

	++m_juggle;
	seekKey(best, kBlendJuggle);
	return true;
}

void Character::seekKey(int key, int blendFrames)
{
	if (blendFrames > 0 && m_current)
	{
		// 同じモーションの、今表示しているキーから混ぜる（Play のブレンドと同じ仕組み）
		m_blendFrom    = m_current;
		m_blendFromKey = m_key;
		m_blendTotal   = blendFrames;
		m_blendLeft    = blendFrames;
	}
	// Update は「表示するキー = 範囲の先頭 + (int)(F × 1F のキー数)」なので、その逆算で F を決める
	const float keysPerFrame = (float)kKeysPerSec * m_speed / (float)kGameFps;
	m_frame     = (int)std::ceil((float)(key - m_clipBegin) / keysPerFrame);
	m_finished  = false;
	m_rootValid = false;	// 巻き戻した差分で横に飛ばないよう、差分を取り直す
}

bool Character::IsHittable() const
{
	if (m_state != CharState::Hit) return true;
	const AirProfile& air = airProfile(m_current);
	return !air.air || m_key < air.juggleEnd;	// 浮くやられは、落ちて低くなるまでだけ当たる
}

const Character::AirProfile& Character::airProfile(const aiAnimation* a) const
{
	auto it = m_airCache.find(a);
	if (it != m_airCache.end()) return it->second;
	return m_airCache.emplace(a, MakeAirProfile(a)).first->second;
}

Character::AirProfile Character::MakeAirProfile(const aiAnimation* a)
{
	AirProfile prof;
	if (a)
	{
		// 腰（Hips）の位置のキーから高さを並べる（GetRootXZ と同じ探し方）
		for (unsigned int c = 0; c < a->mNumChannels; ++c)
		{
			const aiNodeAnim* ch = a->mChannels[c];
			if (std::string(ch->mNodeName.C_Str()).find("Hips") == std::string::npos) continue;
			for (unsigned int k = 0; k < ch->mNumPositionKeys; ++k)
				prof.hipsY.push_back(ch->mPositionKeys[k].mValue.y);
			break;
		}
	}
	if (!prof.hipsY.empty())
	{
		const float ground = prof.hipsY.front();	// 最初のキー（構えの形）の腰の高さ
		prof.apex = (int)(std::max_element(prof.hipsY.begin(), prof.hipsY.end()) - prof.hipsY.begin());
		const float rise = prof.hipsY[prof.apex] - ground;
		prof.air = rise > ground * 0.3f;			// 構えの腰の高さの 3 割より高く上がるなら浮くやられ

		// 頂点の後、上がった量の 15% の高さより下がったら、もう地面すれすれ（ここから当たらない）
		const float low = ground + rise * 0.15f;
		prof.juggleEnd = (int)prof.hipsY.size();
		for (int k = prof.apex; k < (int)prof.hipsY.size(); ++k)
			if (prof.hipsY[k] < low) { prof.juggleEnd = k; break; }
	}
	return prof;
}

bool Character::IsCrouching() const
{
	return m_state == CharState::CrouchDown || m_state == CharState::Crouch ||
	       m_state == CharState::CrouchGuard || m_state == CharState::CrouchGuardEnd;
}

bool Character::CanGuard() const
{
	// しゃがみ（しゃがみ始め・ガード中・ガードから戻る途中も含む）は 1、
	// 立ち（構え・歩き・立ち上がり・立ちガード中）は 4。攻撃中・やられ中・ジャンプ中・ステップ中はガードできない
	if (IsCrouching()) return m_guardDir == 1;
	const bool standing = m_state == CharState::Stand || m_state == CharState::Walk ||
	                      m_state == CharState::CrouchUp || m_state == CharState::StandGuard;
	return standing && m_guardDir == 4;
}

void Character::Guard(int blockstun)
{
	// 今の形からガードの形へ少し混ぜる。ガード中にもう一度受けたら先頭から（連続ガード）
	// Play は状態を Stand にするので、成功したあとで上書きする。Play が硬直を消すので、そのあとで入れる
	if (IsCrouching())
	{
		if (Play(motions.guardHit, false, kBlendGuard)) { m_state = CharState::CrouchGuard; setStun(blockstun); return; }
	}
	else
	{
		if (Play(motions.standGuardHit, false, kBlendGuard)) { m_state = CharState::StandGuard; setStun(blockstun); return; }
	}
	TakeHit(std::string(), blockstun);	// ガードのモーションが無ければ、やられにしておく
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
	if (!IsReady() || !IsHittable()) return;	// 当たらない間（浮くやられの着地〜起き上がり）はやられ判定なし

	const Matrix4x4 w = World();
	const float facing = Hurtbox::FacingOf(w);	// 向きで「前方へのずれ」の向きが変わる
	// しゃがみ始め・立ち上がりなどは「状態の形」、それ以外はモーションの今の形。どちらもモデル空間 → ワールド（描画と同じ行列）
	const std::map<std::string, Vector3>* ref = hurtPose();
	const auto bonePos = [&](const std::string& name, Vector3& p) {
		if (ref)
		{
			const auto it = ref->find(name);
			if (it == ref->end()) return false;
			p = it->second;
		}
		else if (!m_mesh->GetBonePosition(name, p))
		{
			return false;
		}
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
		// しゃがみ・立ち上がりの途中から立ち技を出すときも、腰の高さが違うので 2F だけ混ぜる
		const bool fromLow = (m_state == CharState::Crouch || m_state == CharState::CrouchDown || m_state == CharState::CrouchUp);
		enterMove(CharState::Attack, motions.standAttack[atk], fromLow ? kBlendCrouchAttack : 0);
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
	// 同時押しは強い技を優先する（必殺技 → 強K → 強P → 弱K → 弱P）
	if (in.Pressed(BtnSP)) return AtkSP;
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
	if (move.empty()) return;	// 技が割り当てられていないボタン（必殺技の初期値など）は何もしない
	if (PlayMove(move, false, blendFrames)) m_state = s;	// PlayMove（Play）が Stand に戻すので、成功したあとで上書きする
}

void Character::settleCrouch(const InputBuffer& in, int blendFrames)
{
	// 1（後ろ下）もしゃがみ。ガードは攻撃が当たったときだけ
	const int d = in.Dir(Facing());
	if (d == 1 || d == 2 || d == 3) enter(CharState::Crouch, motions.crouch, true, blendFrames);
	else                            enter(CharState::CrouchUp, motions.crouchUp, false, blendFrames);
}

void Character::standUp(const InputBuffer& in)
{
	// しゃがみきっていたか（しゃがみ始めの途中なら、立ち上がりのモーションではなく構えへ混ぜて戻す）
	const bool crouched = (m_state == CharState::Crouch);
	if (tryStartMove(in)) return;		// 技・ステップ・ジャンプはこの F から出せる
	updateWalk(in);						// 4・6 なら歩き（後ろ歩きはそのままガードになる）
	if (m_state == CharState::Walk) return;
	if (crouched) enter(CharState::CrouchUp, motions.crouchUp, false);
	else          Play(idleName, true, kBlendMove);
}

void Character::captureBones(std::map<std::string, Vector3>& out) const
{
	// 今のメッシュの姿勢から、やられ判定に使う骨（候補の骨と、判定の定義に入っている骨）の位置を取る（モデル空間）
	out.clear();
	const auto take = [&](const std::string& bone) {
		Vector3 p;
		if (!out.count(bone) && m_mesh->GetBonePosition(bone, p)) out[bone] = p;
	};
	for (const std::string& b : Hurtbox::CandidateBones()) take(b);
	for (const HurtboxDef& d : Hurtbox::Defs())
		for (const std::string& b : d.bones) take(b);
}

void Character::captureRefPoses()
{
	// 立ち（構えの最初のキー）・しゃがみ（しゃがみ中の最初のキー）の骨の位置を、やられ判定用に取っておく。
	// メッシュの姿勢をいったん書き換えるので、Update の最初（この F の姿勢を作る前）に呼ぶ
	const auto capture = [&](const std::string& motion, std::map<std::string, Vector3>& out) {
		out.clear();
		aiAnimation* a = m_lib ? m_lib->Get(motion) : nullptr;
		if (!a) return;
		m_mesh->SetCurentAnimation(a);
		int key = 0;
		m_mesh->Update(m_bones, key);
		captureBones(out);
	};
	capture(idleName, m_refStand);
	capture(motions.crouch, m_refCrouch);
	m_refStandName  = idleName;
	m_refCrouchName = motions.crouch;
	m_mesh->SetCurentAnimation(m_current);	// 再生中のモーションに戻す（姿勢はこのあと Update で作り直す）
}

const std::map<std::string, Vector3>* Character::hurtPose() const
{
	// 状態は入力した F で変わる。モーションが追いつくまでの間は、やられ判定を「状態の形」で作り、判定も同じ F で切り替える
	//   しゃがみ始め → しゃがみの形 / 立ち上がり → 構えの形 / それ以外で混ぜている間 → 混ぜる前の新しいモーションの形
	const std::map<std::string, Vector3>* ref = nullptr;
	switch (m_state)
	{
	case CharState::CrouchDown: ref = &m_refCrouch; break;
	case CharState::CrouchUp:   ref = &m_refStand;  break;
	default:                    if (m_hurtBlend) ref = &m_blendPose; break;
	}
	return (ref && !ref->empty()) ? ref : nullptr;	// 形が取れていなければモーションの今の形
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