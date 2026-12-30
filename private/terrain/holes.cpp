#include <tge/terrain/holes.hpp>

#include <tge/terrain/grid.hpp>
#include <tge/terrain/tile.hpp>

namespace Tge::Terrain
{
//////////////////////////////////////////////////////////////////////////
bool IsHole(STile const& tile, uint32_t const x, uint32_t const z)
{
	return !tile.holes.empty() && ((tile.holes[z * HoleWordsPerRow + x / 32u] >> (x % 32u)) & 1u) != 0u;
}

//////////////////////////////////////////////////////////////////////////
bool HasGroundAt(STile const& tile, uint32_t const x, uint32_t const z)
{
	bool hasGround{ tile.holes.empty() };

	for (uint32_t corner{ 0u }; corner < 4u && !hasGround; ++corner)
	{
		uint32_t const left{ corner & 1u };
		uint32_t const back{ corner >> 1u };

		hasGround = x >= left && z >= back && x - left < QuadsPerTile && z - back < QuadsPerTile && !IsHole(tile, x - left, z - back);
	}

	return hasGround;
}
} // namespace Tge::Terrain
