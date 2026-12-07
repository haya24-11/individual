//#include	<cassert>
//#include	<iostream>
//#include	"CAnimationData.h"
//
//const aiScene* CAnimationData::LoadAnimation(const std::string filename, const std::string name)
//{
//	// シーン情報を構築
//	m_Animation[name] = m_importer.ReadFile(
//		filename.c_str(),
//		aiProcess_ConvertToLeftHanded);
//	assert(m_Animation[name]);
//
//	if (m_Animation[name] == nullptr) {
//		std::cout << " animation load error " << filename  << " " << m_importer.GetErrorString();
//	}
//
//	return m_Animation[name];
//}
//
//// 指定した名前のアニメーションデータを取得する
//aiAnimation* CAnimationData::GetAnimation(const char* name, int idx) {
//
//	aiAnimation* animation = m_Animation[name]->mAnimations[idx];
//
//	return animation;
//}


#include	<cassert>
#include	<cmath>
#include	<iostream>
#include	<map>
#include	<vector>
#include	"CAnimationData.h"

namespace
{
	// keys のうち、時刻が grid（昇順）にあるものだけを前へ詰める。詰めたあとの数を返す（配列そのものは触らない）
	template <class Key>
	unsigned KeepOnGrid(Key* keys, unsigned n, const std::vector<double>& grid)
	{
		unsigned w = 0, g = 0;
		for (unsigned r = 0; r < n && g < grid.size(); ++r)
		{
			while (g < grid.size() && grid[g] < keys[r].mTime - 1e-4) ++g;	// keys[r] より前の格子は飛ばす
			if (g < grid.size() && std::abs(grid[g] - keys[r].mTime) <= 1e-4) { keys[w++] = keys[r]; ++g; }
		}
		return w;
	}

	// 詰めるとちょうど base 個になるときだけ詰める（そうでなければ元の形のまま触らない）
	template <class Key>
	void AlignArray(Key* keys, unsigned& n, unsigned base, const std::vector<double>& grid)
	{
		if (n <= base) return;
		unsigned hit = 0, g = 0;
		for (unsigned r = 0; r < n && g < grid.size(); ++r)		// まず数えるだけ
		{
			while (g < grid.size() && grid[g] < keys[r].mTime - 1e-4) ++g;
			if (g < grid.size() && std::abs(grid[g] - keys[r].mTime) <= 1e-4) { ++hit; ++g; }
		}
		if (hit == base) n = KeepOnGrid(keys, n, grid);
	}

	// FBX は回転をオイラー角で持つので、角度が ±180° をまたぐと assimp が読み込み時に間へキーを足す。
	// このプロジェクトはキーを番号で引く（CurrentFrame % キー数）ため、1 本の骨だけキーが増えると他の骨とずれる。
	// いちばん多くの骨が持つキー数を正しい数とみなし、その時刻に無いキー（足されたキー）を落として揃える
	void AlignKeyCounts(aiAnimation* a)
	{
		std::map<unsigned, int> freq;
		for (unsigned c = 0; c < a->mNumChannels; ++c)
			if (a->mChannels[c]->mNumRotationKeys >= 2) ++freq[a->mChannels[c]->mNumRotationKeys];
		if (freq.size() < 2) return;		// 全部そろっている（よくある場合）

		unsigned base = 0; int best = 0;
		for (const auto& [n, cnt] : freq) if (cnt > best) { best = cnt; base = n; }

		std::vector<double> grid;			// 基準の時刻：キー数が base の骨の回転キーの時刻
		for (unsigned c = 0; c < a->mNumChannels && grid.empty(); ++c)
		{
			const aiNodeAnim* ch = a->mChannels[c];
			if (ch->mNumRotationKeys != base) continue;
			for (unsigned k = 0; k < base; ++k) grid.push_back(ch->mRotationKeys[k].mTime);
		}

		for (unsigned c = 0; c < a->mNumChannels; ++c)
		{
			aiNodeAnim* ch = a->mChannels[c];
			AlignArray(ch->mRotationKeys, ch->mNumRotationKeys, base, grid);
			AlignArray(ch->mPositionKeys, ch->mNumPositionKeys, base, grid);
			AlignArray(ch->mScalingKeys,  ch->mNumScalingKeys,  base, grid);
		}
	}
}

const aiScene* CAnimationData::LoadAnimation(const std::string& filename, const std::string& name)
{
	Entry e;
	e.importer = std::make_unique <Assimp::Importer>();

	//シーン情報を構築
	e.scene = e.importer->ReadFile(
		filename.c_str(),
		aiProcess_ConvertToLeftHanded);
	
	if (e.scene == nullptr || e.scene->mNumAnimations == 0)
	{
		std::cout << "animation load error" << filename << " " << e.importer->GetErrorString() << std::endl;
		return nullptr;
	}

	// 骨ごとのキー数を揃える（オイラー角の折り返しで assimp が足したキーを落とす）
	for (unsigned i = 0; i < e.scene->mNumAnimations; ++i)
		AlignKeyCounts(e.scene->mAnimations[i]);

	const aiScene* scene = e.scene;
	m_Animation[name] = std::move(e);
	return scene;

}

aiAnimation* CAnimationData::GetAnimation(const std::string& name, int idx)const
{
	auto it = m_Animation.find(name);
	if (it == m_Animation.end()) return nullptr;

	const aiScene* scene = it->second.scene;
	if (idx < 0 || (unsigned int)idx >= scene->mNumAnimations) return nullptr;


	return scene->mAnimations[idx];
}

const aiScene* CAnimationData::GetAiScene(const std::string& name) const 
{
	auto it = m_Animation.find(name);
	return (it == m_Animation.end()) ? nullptr : it->second.scene;
}