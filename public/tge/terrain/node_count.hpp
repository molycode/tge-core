#pragma once

#include <tge/math/types.hpp>
#include <cstdint>

namespace Tge::Terrain
{
struct SNodeCount final
{
	uint64_t numTiles{ 0u };
	uint64_t numNodes{ 0u };   // the tiles and the coarser levels made of them
	uint64_t numHoled{ 0u };   // of the coarser ones those that reach beyond the tiles, where they have holes
	uint32_t numLevels{ 0u };  // that of the tiles among them

	bool operator==(SNodeCount const&) const = default;
};

// Of a ground of tiles of level 0 alone, from the place `least` to before `most`, whatever MaxNodes says: up to 2^31 tiles a side.
SNodeCount CountNodes(Math::IVec2 const& least, Math::IVec2 const& most);
} // namespace Tge::Terrain
