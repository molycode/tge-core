#include <tge/terrain/node_count.hpp>

#include <tge/math/functions.hpp>
#include <tge/terrain/grid.hpp>

namespace Tge::Terrain
{
//////////////////////////////////////////////////////////////////////////
SNodeCount CountNodes(Math::IVec2 const& least, Math::IVec2 const& most)
{
	SNodeCount count{};

	if (least.x < most.x && least.y < most.y)
	{
		auto const countAlong = [](int32_t const first, int32_t const last, uint32_t const level)
		{
			return static_cast<uint64_t>((int64_t{ last } >> level) - (int64_t{ first } >> level) + 1);
		};

		// Of them those that lie within the tiles.
		auto const countWithin = [](int32_t const first, int32_t const end, uint32_t const level)
		{
			int64_t const firstWithin{ -(-int64_t{ first } >> level) };

			return static_cast<uint64_t>(Math::Max((int64_t{ end } >> level) - firstWithin, int64_t{ 0 }));
		};

		uint64_t numOfLevel{ 0u };

		for (uint32_t level{ 0u }; level == 0u || numOfLevel > MaxCoarsestNodes; ++level)
		{
			numOfLevel = countAlong(least.x, most.x - 1, level) * countAlong(least.y, most.y - 1, level);
			count.numTiles = (level == 0u) ? numOfLevel : count.numTiles;
			count.numNodes += numOfLevel;
			count.numHoled += numOfLevel - countWithin(least.x, most.x, level) * countWithin(least.y, most.y, level);
			++count.numLevels;
		}
	}

	return count;
}
} // namespace Tge::Terrain
