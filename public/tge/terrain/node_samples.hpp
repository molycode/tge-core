#pragma once

#include <tge/terrain/grid.hpp>
#include <tge/terrain/side.hpp>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace Tge::Terrain
{
struct SLevelGaps;

// The samples of a node's own level that lie one beyond each of its sides, as its normals go by them.
struct SNodeRing final
{
	static constexpr uint32_t NumSamples{ NumSides * SamplesPerSide };
	static constexpr uint32_t NumGroundWords{ (NumSamples + 31u) / 32u };

	std::array<uint16_t, NumSamples>     heights{};    // along x or z, one ESide after the other; 0 where there is no ground
	std::array<uint32_t, NumGroundWords> hasGround{};  // a bit each

	bool operator==(SNodeRing const&) const = default;
};

// What has to be kept of a node, or read from somewhere, for CHeightField::MakeNode to make it again.
struct SNodeSamples final
{
	// STile's and SNode's of the same names.
	std::vector<uint16_t>                heights;
	std::vector<uint32_t>                holes;
	std::vector<uint16_t>                kinds;
	std::vector<uint32_t>                painted;
	std::vector<uint16_t>                givenEdges;
	SNodeRing                            ring;
	std::array<uint32_t, PatchesPerTile> kindsUnder{};  // SPatch::kinds
	std::shared_ptr<SLevelGaps const>    pGaps;         // of a node with finer ones; its highest and lowest may be left out, but for an Edit
};
} // namespace Tge::Terrain
