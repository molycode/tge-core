#pragma once

#include <tge/math/intersection.hpp>
#include <tge/math/types.hpp>
#include <tge/non_copyable.hpp>
#include <tge/terrain/node.hpp>
#include <tge/terrain/ray_hit.hpp>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <vector>

namespace Tge::Terrain
{
struct SOnTheWay;
struct SRayWalk;
struct STerrainData;

// The ground of a terrain: its tiles and, made of them, the coarser ones over them, for whoever draws it and whoever asks how high it is.
// Places are m from the terrain's origin. Any number of threads may ask it once it is initialized.
class CHeightField final : SNoCopyNoMove
{
public:

	CHeightField() = default;

	// Why not, where the tiles make no ground: one over another, one beside another of less than half its size, or samples they share
	// that differ. It is empty then.
	std::expected<void, std::string> Initialize(STerrainData&& data);

	// Those of the coarsest level come last, at most four, and all the ground lies under them.
	auto GetNodes() const
	{
		return std::views::transform(m_nodes, [](std::shared_ptr<SNode> const& pNode) -> SNode const& { return *pNode; });
	}

	SNode const& GetNode(uint32_t const index) const { return *m_nodes[index]; }
	uint32_t     GetNumLevels() const { return m_numLevels; }

	// The place in GetNodes of a level's node, or InvalidIndex where it has none there. The level is one of GetNumLevels.
	uint32_t FindNode(uint32_t level, Math::IVec2 const& place) const;

	float         GetSpacing() const { return m_spacing; }
	float         GetHeightOffset() const { return m_heightOffset; }
	float         GetHeightStep() const { return m_heightStep; }
	float         GetHeightOf(uint16_t const sample) const { return m_heightOffset + m_heightStep * static_cast<float>(sample); }
	Math::CAABB const& GetBounds() const { return m_bounds; }

	// Of the finest ground there. None in its holes and beside it, where its edges of most x and z are too.
	std::optional<float> GetHeight(Math::Vec2 const& place) const;

	// The first of the finest ground's triangles a ray meets, from above or below. None too for a ray that is no number somewhere.
	std::optional<SRayHit> Raycast(Math::SRay const& ray, float reach) const;

private:

	std::expected<void, std::string> AddTiles(std::vector<STile>& tiles);
	std::expected<void, std::string> AddParents();
	std::expected<void, std::string> CheckSizes();
	std::expected<void, std::string> CheckEdges() const;
	void                             FindBounds();

	// Of a node, by those that are made: its children, those beside it and the coarser one beyond an edge.
	void FillParent(SNode& node) const;
	void FindNormals(SNode& node) const;
	// Beside a coarser tile a finer one's edge runs from each sample they share to the next, or the ground had a step there.
	void StraightenEdges(SNode& node) const;
	void FindHeights(SNode& node) const;
	void FindError(SNode& node) const;

	void     WalkInOrder(std::span<uint32_t const, 4u> nodes, SRayWalk& walk) const;
	void     Walk(SOnTheWay const& next, SRayWalk& walk) const;
	void     WalkQuads(SNode const& node, SRayWalk& walk) const;

	std::vector<std::shared_ptr<SNode>> m_nodes;       // by level, the finest first, and each level's by its place
	std::vector<uint32_t>               m_levelStarts; // one a level, and the number of nodes
	uint32_t                            m_numLevels{ 0u };
	float                               m_spacing{ 1.0f };
	float                               m_heightOffset{ 0.0f };
	float                               m_heightStep{ 0.0f };
	Math::CAABB                         m_bounds{};
};
} // namespace Tge::Terrain
