#pragma once

#include	"CAnimationMesh.h"
#include    "transform.h"

class CAnimationMeshBlender : public CAnimationMesh
{
public:

    // モーションブレンドステート
    struct blendanimstate {
        const aiAnimation* animatiodata = nullptr;  // アニメーションデータ
        double             timeSec = 0.0;           // このアニメーションの再生位置
        float              speed = 1.0f;            // スピード
        bool               loop = true;             // ループ再生するか否か
    };

    void SetFromAnimation(
        const aiAnimation* animatiodata,
        bool loop=true,
        float = 1.0f);

    void SetToAnimation(
        const aiAnimation* animatiodata,
        bool loop = true, 
        float = 1.0f);

    void UpdateBlended(
        BoneCombMatrix& outBoneComb, 
        int& CurrentFrame);

    void SetBlendrate(float rate) {
        m_blendrate = rate;
    }

    // 切り替えのクロスフェード。
    // from は切り替えた瞬間の姿勢（fromKey で止めたまま）、to は新しいモーションの toKey。
    // rate = 0 で from の姿勢、1 で to の姿勢になる。
    // UpdateBlended と違い、前後のモーションを別々のキー番号で読む
    void UpdateCrossFade(
        BoneCombMatrix& outBoneComb,
        const aiAnimation* from, int fromKey,
        const aiAnimation* to,   int toKey,
        float rate);

private:

    // ローカルポーズのブレンド
    void BlendLocalPose(
        const std::unordered_map<std::string, SRTQ>& localposefrom,
        const std::unordered_map<std::string, SRTQ>& localposeto,
        float rate,
        std::unordered_map<std::string, SRTQ>& blendedlocalpose);

	// cross fade用
	float	m_blendrate = 1.0f;    // ブレンド割合 from * (1-m_blendarate) + to*m_blendarate

	// ブレンドするアニメーションの設定
    blendanimstate    m_fromblendstate;
    blendanimstate    m_toblendstate;

};
