#pragma once

#include <tge/index.hpp>
#include <tge/terrain/grid.hpp>
#include <tge/terrain/packed_normal.hpp>
#include <tge/terrain/patch.hpp>
#include <tge/terrain/tile.hpp>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace Tge::Terrain
{
struct SLevelGaps;

// A tile of the terrain's file, or one made of every second sample of the four beneath it. Without its samples (HasSamples) it says of itself its place, its bounds, its error
// and its links, and of its patches what was known when they were there last: before that, that they may have ground anywhere within its bounds.
struct SNode final
{
	STile                              tile;      // where one beneath it is missing, so are its quads
	uint64_t                           edition{ 0u };  // the same number is the same ground, whichever field has it and whether or not its samples are there
	std::vector<SPackedNormal>         normals;   // SamplesPerTile
	std::array<SPatch, PatchesPerTile> patches{}; // a row along x after the other
	std::array<uint32_t, 4>            children{ InvalidIndex, InvalidIndex, InvalidIndex, InvalidIndex };  // a row along x after the other
	uint32_t                           parent{ InvalidIndex };
	uint16_t                           lowest{ 0u };        // of the finest ground in it
	uint16_t                           highest{ 0u };
	float                              error{ 0.0f };       // m, that its ground is at most above or below the finest in it, holes aside
	uint32_t                           coarserSides{ 0u };  // a bit an ESide beyond which the ground is twice as coarse
	std::vector<uint16_t>              givenEdges;          // where it has such a side: its heights along each ESide before those were straightened, SamplesPerSide each
	bool                               isLeaf{ false };
	std::shared_ptr<SLevelGaps const>  pGaps;                  // to the finer levels' ground; none for a leaf
};

inline bool HasSamples(SNode const& node) { return !node.tile.heights.empty(); }
} // namespace Tge::Terrain
