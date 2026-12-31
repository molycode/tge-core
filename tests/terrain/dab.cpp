#include "dab.hpp"

#include <tge/terrain/grid.hpp>
#include <tge/terrain/kinds.hpp>
#include <tge/terrain/terrain_data.hpp>
#include <cstddef>

namespace Tge::Terrain
{
//////////////////////////////////////////////////////////////////////////
std::vector<STile> Apply(STerrainData& data, SDab const& dab)
{
	std::vector<STile> changed;

	for (STile& tile : data.tiles)
	{
		int32_t const step{ 1 << tile.level };
		bool          isChanged{ false };

		auto const isWithin = [&](Math::IVec2 const& twiceAt)
		{
			Math::IVec2 const away{ twiceAt - 2 * dab.centre };

			return away.x * away.x + away.y * away.y <= 4 * dab.radius * dab.radius;
		};

		for (uint32_t i{ 0u }; i < SamplesPerTile; ++i)
		{
			Math::IVec2 const sample{ static_cast<int32_t>(i % SamplesPerSide), static_cast<int32_t>(i / SamplesPerSide) };
			Math::IVec2 const at{ (tile.place * static_cast<int32_t>(QuadsPerTile) + sample) * step };

			if (isWithin(2 * at))
			{
				tile.heights[i] = static_cast<uint16_t>(tile.heights[i] + dab.lift);
				isChanged       = true;

				if (dab.kind != 0u)
				{
					tile.kinds.resize(SamplesPerTile);
					tile.kinds[i] = PackKinds(SKinds{ .first = dab.kind, .second = dab.kind, .share = 0u });
				}
			}

			if (dab.cuts && sample.x < static_cast<int32_t>(QuadsPerTile) && sample.y < static_cast<int32_t>(QuadsPerTile) && isWithin(2 * at + step))
			{
				tile.holes.resize(HoleWordsPerTile);
				tile.holes[static_cast<size_t>(sample.y) * HoleWordsPerRow + static_cast<size_t>(sample.x) / 32u] |= 1u << (sample.x % 32);
				isChanged = true;
			}
		}

		if (isChanged)
		{
			changed.emplace_back(tile);
		}
	}

	return changed;
}
} // namespace Tge::Terrain
