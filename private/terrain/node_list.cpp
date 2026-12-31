#include <tge/terrain/node_list.hpp>

#include <algorithm>
#include <utility>

namespace Tge::Terrain
{
//////////////////////////////////////////////////////////////////////////
CNodeList::CNodeList(std::span<std::shared_ptr<SNode> const> const nodes)
	: m_size{ static_cast<uint32_t>(nodes.size()) }
{
	for (size_t first{ 0u }; first < nodes.size(); first += NodesPerChunk)
	{
		auto pChunk{ std::make_shared<TChunk>() };
		std::ranges::copy(nodes.subspan(first, std::min(size_t{ NodesPerChunk }, nodes.size() - first)), pChunk->begin());
		m_chunks.emplace_back(std::move(pChunk));
	}

	m_isOwn.resize(m_chunks.size(), 1u);
}

//////////////////////////////////////////////////////////////////////////
// Whoever is copied is not changed any more: a field is not, once it is made.
CNodeList::CNodeList(CNodeList const& other)
	: m_chunks{ other.m_chunks }, m_isOwn(other.m_chunks.size(), 0u), m_size{ other.m_size }
{
}

//////////////////////////////////////////////////////////////////////////
CNodeList& CNodeList::operator=(CNodeList const& other)
{
	*this = CNodeList{ other };

	return *this;
}

//////////////////////////////////////////////////////////////////////////
void CNodeList::Replace(uint32_t const index, std::shared_ptr<SNode> pNode)
{
	uint32_t const chunk{ index / NodesPerChunk };

	if (m_isOwn[chunk] == 0u)
	{
		m_chunks[chunk] = std::make_shared<TChunk>(*m_chunks[chunk]);
		m_isOwn[chunk]  = 1u;
	}

	(*m_chunks[chunk])[index % NodesPerChunk] = std::move(pNode);
}
} // namespace Tge::Terrain
