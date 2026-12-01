#include "MotionLibrary.h"
#include <algorithm>
#include <filesystem>

void MotionLibrary::Scan(const std::string& folder)
{
	namespace fs = std::filesystem;
	m_list.clear();

	const fs::path root = folder;
	if (!fs::exists(root)) return;

	for (const auto& e:fs::recursive_directory_iterator(root))
	{
		if (!e.is_regular_file() || e.path().extension() != ".fbx")continue;
		std::string name = e.path().stem().string();
		if (name == "X Bot")continue;
		m_list.push_back({ name,e.path().generic_string() });
	}
	std::sort(m_list.begin(), m_list.end(),
		[](const Entry& a, const Entry& b) {return a.name < b.name; });

}

aiAnimation* MotionLibrary::Get(const std::string& name)
{
	if (!m_cache.Contains(name))
	{
		auto it = std::find_if(m_list.begin(), m_list.end(),
			[&](const Entry& m) { return m.name == name; });
		if (it == m_list.end()) return nullptr;
		if (!m_cache.LoadAnimation(it->path, name)) return nullptr;
	}
	return m_cache.GetAnimation(name);
}

bool MotionLibrary::IsLoaded(const std::string& name)const
{
	return m_cache.Contains(name);
}

int MotionLibrary::CountKeys(const aiAnimation* a)
{
	int n =0 ;
	for (unsigned int c = 0; c < a->mNumChannels; ++c)
		n = std::max(n, (int)a->mChannels[c]->mNumRotationKeys);
	return n;
}
