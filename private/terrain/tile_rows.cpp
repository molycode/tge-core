#include "tile_rows.hpp"

#include <tge/math/functions.hpp>
#include <tge/terrain/grid.hpp>
#include <tge/terrain/tile.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace Tge::Terrain
{
//////////////////////////////////////////////////////////////////////////
STileRows JoinRows(STileRows const& one, STileRows const& other)
{
	return (one.HasAny() && other.HasAny()) ? STileRows{ .first = Math::Min(one.first, other.first), .end = Math::Max(one.end, other.end) } : (one.HasAny() ? one : other);
}

//////////////////////////////////////////////////////////////////////////
STileRows FindOtherRows(STile const& before, STile const& after, Math::UVec2 const& first, uint32_t const numQuads)
{
	STileRows rows;

	for (uint32_t z{ 0u }; z <= numQuads; ++z)
	{
		size_t const from{ size_t{ first.y + z } * SamplesPerSide + first.x };

		if (!std::ranges::equal(std::span{ before.heights }.subspan(from, numQuads + 1u), std::span{ after.heights }.subspan(from, numQuads + 1u)))
		{
			rows = JoinRows(rows, STileRows{ .first = z - Math::Min(z, 1u), .end = Math::Min(z + 1u, numQuads) });
		}
	}

	return rows;
}

//////////////////////////////////////////////////////////////////////////
STileRows FindOtherRows(STile const& before, STile const& after)
{
	STileRows rows{ FindOtherRows(before, after, Math::UVec2{ 0u }, QuadsPerTile) };

	auto const holesOf = [](STile const& tile, uint32_t const z)
	{
		std::array<uint32_t, HoleWordsPerRow> holes{};

		if (!tile.holes.empty())
		{
			std::ranges::copy(std::span{ tile.holes }.subspan(size_t{ z } * HoleWordsPerRow, HoleWordsPerRow), holes.begin());
		}

		return holes;
	};

	for (uint32_t z{ 0u }; z < QuadsPerTile && !(before.holes.empty() && after.holes.empty()); ++z)
	{
		rows = (holesOf(before, z) != holesOf(after, z)) ? JoinRows(rows, STileRows{ .first = z, .end = z + 1u }) : rows;
	}

	return rows;
}
} // namespace Tge::Terrain
