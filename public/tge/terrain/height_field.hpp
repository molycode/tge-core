#pragma once

#include <tge/math/intersection.hpp>
#include <tge/math/types.hpp>
#include <tge/non_copyable.hpp>
#include <tge/terrain/ground_height.hpp>
#include <tge/terrain/node.hpp>
#include <tge/terrain/node_at.hpp>
#include <tge/terrain/node_list.hpp>
#include <tge/terrain/side.hpp>
#include <tge/terrain/ray_hit.hpp>
#include <array>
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
struct SLayout;
struct SNodeRing;
struct SOnTheWay;
struct SRayWalk;
struct STerrainData;
struct STerrainIndex;
struct SNodeSamples;
struct STile;
struct STileRows;

// The ground of a terrain: its tiles and, made of them, the coarser ones over them, for whoever draws it and whoever asks how high it is.
// Places are m from the terrain's origin. Any number of threads may ask it once it is initialized.
class CHeightField final : SNoCopyNoMove
{
public:

	// A changed node's normals go by those beside it, and theirs by the ones beside them.
	static constexpr int32_t NodesRoundAnEdit{ 2 };

	CHeightField() = default;

	// Why not, where the tiles make no ground: one over another, one beside another of less than half its size, or samples they share
	// that differ. It is empty then.
	std::expected<void, std::string> Initialize(STerrainData&& data);

	// The ground with these tiles in the place of its own of the same places and sizes, as Initialize would make it of them all. It shares every node
	// that stays as it is, so the time goes by the tiles, and whoever keeps the one before keeps little. Why not, where they do not fit, or where the ground round them
	// is not all there: of each level as many nodes as NodesRoundAnEdit to every side, and every tile that touches one of them.
	std::expected<std::shared_ptr<CHeightField const>, std::string> Edit(std::vector<STile>&& tiles) const;

	// A ground of which nothing but this is there yet: WithNodes brings its samples, first those of the coarsest level, which every question needs. Two of the same contents are of the same
	// editions. Why not, as above.
	std::expected<void, std::string> Initialize(STerrainIndex const& index);
	// The same where that is `known`, a ground there is already: its nodes have the editions they have in it.
	std::expected<void, std::string> Initialize(STerrainIndex const& index, CHeightField const& known);

	// What such an index has to say of this ground, but for its contents.
	STerrainIndex GetIndex() const;

	// The ground with these nodes for its own at their places: ones made of its samples (MakeNode), ones without them, or another field's of the same tiles. A node with samples has those
	// of the one over it there as well, and of the finer ones of a node all have them or none.
	std::shared_ptr<CHeightField const> WithNodes(std::span<SNodeAt const> nodes) const;

	// Of a node, all that its samples say and that is not worked out of them alone, and the node made of that again, bit for bit. Why not, where they are none.
	SNodeSamples                                         GetSamples(uint32_t node) const;
	std::expected<std::shared_ptr<SNode>, std::string>   MakeNode(uint32_t node, SNodeSamples&& samples) const;

	// Whether the two have the same ground at this place of their lists: after an Edit, that nothing of it has changed.
	bool SharesNode(CHeightField const& other, uint32_t const node) const { return m_nodes[node]->edition == other.m_nodes[node]->edition; }

	// The places in both lists of those that differ in it. Of fields of the same tiles.
	std::vector<uint32_t> FindUnshared(CHeightField const& other) const;

	// Whether two are cut into the same tiles at the same scale, whatever their heights.
	bool HasSameTiles(CHeightField const& other) const;

	// A tile as it was given, but that under its holes the ground goes on. Of a node that is a leaf.
	STile GetTile(uint32_t node) const;
	// All of them: a file that makes the same ground.
	STerrainData GetData() const;

	// Those of the coarsest level come last, at most four, and all the ground lies under them.
	auto GetNodes() const
	{
		return std::views::iota(0u, m_nodes.size()) | std::views::transform([this](uint32_t const index) -> SNode const& { return *m_nodes[index]; });
	}

	SNode const& GetNode(uint32_t const index) const { return *m_nodes[index]; }
	SNodeAt      GetNodeAt(uint32_t const index) const { return SNodeAt{ .index = index, .pNode = m_nodes[index] }; }
	bool         HasFamily(uint32_t node) const;  // whether the finer nodes under it have their samples; of a leaf false
	uint32_t     GetNumLevels() const { return m_numLevels; }
	uint32_t     GetFirstRoot() const;  // of the coarsest level's nodes: from there on they have no parent

	// The place in GetNodes of a level's node, or InvalidIndex where it has none there. The level is one of GetNumLevels.
	uint32_t FindNode(uint32_t level, Math::IVec2 const& place) const;

	// Of the level after a node's the one that has the ground beyond a side of it, or InvalidIndex: its own parent too.
	uint32_t GetCoarserBeside(uint32_t node, ESide side) const;

	float         GetSpacing() const { return m_spacing; }
	float         GetHeightOffset() const { return m_heightOffset; }
	float         GetHeightStep() const { return m_heightStep; }
	float         GetHeightOf(uint16_t const sample) const { return m_heightOffset + m_heightStep * static_cast<float>(sample); }
	Math::CAABB const& GetBounds() const { return m_bounds; }

	// Of the finest ground whose samples are there, which says how far off the finest of all it may be. None in its holes and beside it, where its edges of most x and z are too.
	std::optional<SGroundHeight> FindHeight(Math::Vec2 const& place) const;

	// The first of that ground's triangles a ray meets, from above or below. None too for a ray that is no number somewhere.
	std::optional<SRayHit> Raycast(Math::SRay const& ray, float reach) const;

private:

	static std::expected<void, std::string> AddTiles(std::vector<STile>& tiles, bool hasSamples, std::vector<std::shared_ptr<SNode>>& outNodes);
	// The tiles with the coarser nodes over them, none of which has samples yet.
	std::expected<void, std::string> MakeTree(std::vector<std::shared_ptr<SNode>>&& tiles);
	std::expected<void, std::string> FillParents();
	void                             Clear();
	void                             CopyTo(CHeightField& field) const;
	float                            GetSlopeOfStep(uint32_t level) const;  // by how much it rises a metre where a sample lies one value over the next
	bool                             TakeScale(float spacing, float heightOffset, float heightStep);
	void                             FindLayout(SLayout& layout) const;
	std::expected<void, std::string> CheckSizes();
	// Of these leaves with all that touch them.
	std::expected<void, std::string> CheckEdges(std::span<uint32_t const> leaves) const;
	// Appends the leaves that have a sample in common with a tile, itself among them.
	void                             FindTouching(STile const& tile, std::vector<uint32_t>& outLeaves) const;
	void                             FindBounds();

	// What Edit makes of a copy of the field before.
	bool                             HasGroundRound(uint32_t leaf) const;
	std::expected<void, std::string> Replace(CHeightField const& before, std::vector<STile>& tiles);
	bool                             HasOtherSlopeBeside(CHeightField const& before, uint32_t node, std::span<uint8_t const> isOther) const;

	// Each once, and those of a finer level first.
	std::vector<uint32_t> FindAllOver(std::span<uint32_t const> nodes) const;
	// Of an edit whose nodes `others` have other samples than before: the nodes whose normals go by those, themselves among them.
	std::vector<uint32_t> FindLeaning(CHeightField const& before, std::span<uint32_t const> others, std::span<uint8_t const> isOther) const;
	// And those whose edges do.
	std::vector<uint32_t> FindStraightened(std::span<uint32_t const> others, std::span<uint8_t const> isOther) const;
	bool                  IsStraightenedBy(SNode const& node, std::span<uint8_t const> isOther) const;

	// All of a level's before any of the next, each level's side by side. By their order. False where the job that this is asked in was cancelled: none after
	// that level's is worked on, and any of its own may have been left out.
	bool ForEachByLevel(std::span<uint32_t const> nodes, auto const& work) const;

	// Of a node, by those that are made: its children, those beside it and the coarser one beyond an edge.
	void FillParent(SNode& node) const;
	void FindNormals(SNode& node) const;
	void FindRing(SNode const& node, SNodeRing& outRing) const;
	// Beside a coarser tile a finer one's edge runs from each sample they share to the next, or the ground had a step there.
	void StraightenEdges(SNode& node) const;
	void FindHeights(SNode& node) const;
	void FindError(SNode& node) const;
	void FindGaps(SNode& node) const;
	// Of a node that took another's place, by what of its own and of its children's is another than before. By node: whether it did, and the rows of quads
	// whose gaps are others, which this says of the node itself.
	void UpdateGaps(CHeightField const& before, uint32_t index, std::span<uint8_t const> isOwn, std::span<STileRows> otherRows) const;

	void     WalkInOrder(std::span<uint32_t const, 4u> nodes, SRayWalk& walk) const;
	void     Walk(SOnTheWay const& next, SRayWalk& walk) const;
	void     WalkQuads(SNode const& node, SRayWalk& walk) const;

	CNodeList                      m_nodes;     // by level, the finest first, and each level's by its place
	std::shared_ptr<SLayout const> m_pLayout;   // which all that are made of it by Edit share
	uint32_t                       m_numLevels{ 0u };
	float                          m_spacing{ 1.0f };
	float                          m_heightOffset{ 0.0f };
	float                          m_heightStep{ 0.0f };
	Math::CAABB                    m_bounds{};
};
} // namespace Tge::Terrain
