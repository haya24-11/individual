#pragma once
#include <string>
#include<vector>
#include "system/CAnimationData.h"

class MotionLibrary
{
public:
	struct Entry { std::string name; std::string path; };

	void Scan(const std::string& folder);

	aiAnimation* Get(const std::string& name);

	bool IsLoaded(const std::string& name)const;

	static int CountKeys(const aiAnimation* a);

	const std::vector<Entry>& List()const { return m_list; }

private:
	CAnimationData		m_cache;
	std::vector<Entry>	m_list;
};

