#pragma once

#include <tge/terrain/rule.hpp>
#include <tge/terrain/tile.hpp>
#include <vector>

namespace Tge::Terrain
{
// A terrain as its file has it: tiles of any size, none over another, and beside each only ones of its own size, half or twice it.
struct STerrainData final
{
	float spacing{ 1.0f };       // m, of the samples of level 0

	// m. One range for all of it, or two tiles would round the samples they share each its own way.
	float heightOffset{ 0.0f };  // of a sample of 0
	float heightStep{ 0.01f };   // from one value to the next

	std::vector<STile> tiles;
	std::vector<SRule> rules{};  // by which a tool lays the kinds that no hand has painted, the later over the ones before; the ground is as the tiles have it

	bool operator==(STerrainData const&) const = default;
};
} // namespace Tge::Terrain
