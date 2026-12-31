#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace Tge::Terrain
{
struct SNode;

// A field's nodes, in chunks that a copy shares with it until it replaces one of a chunk's: so another field with a few other nodes costs little,
// however many there are. Of two lists that are copies of one, what they have in common is found by the chunk.
class CNodeList final
{
public:

	static constexpr uint32_t NodesPerChunk{ 256u };

	CNodeList() = default;
	explicit CNodeList(std::span<std::shared_ptr<SNode> const> nodes);

	CNodeList(CNodeList const& other);
	CNodeList(CNodeList&&) noexcept = default;
	CNodeList& operator=(CNodeList const& other);
	CNodeList& operator=(CNodeList&&) noexcept = default;

	uint32_t size() const { return m_size; }

	std::shared_ptr<SNode> const& operator[](uint32_t const index) const { return (*m_chunks[index / NodesPerChunk])[index % NodesPerChunk]; }

	void Replace(uint32_t index, std::shared_ptr<SNode> pNode);

	bool Shares(CNodeList const& other, uint32_t const index) const { return SharesChunk(other, index / NodesPerChunk) || (*this)[index] == other[index]; }

	// Whether two of the same length have all of a chunk's nodes in common. False also says that they may.
	bool SharesChunk(CNodeList const& other, uint32_t const chunk) const { return m_chunks[chunk] == other.m_chunks[chunk]; }

private:

	using TChunk = std::array<std::shared_ptr<SNode>, NodesPerChunk>;

	std::vector<std::shared_ptr<TChunk>> m_chunks;
	std::vector<uint8_t>                 m_isOwn;  // by chunk: no other list has it, so that it may be changed
	uint32_t                             m_size{ 0u };
};
} // namespace Tge::Terrain
