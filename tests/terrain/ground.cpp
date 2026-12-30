#include "ground.hpp"

#include <tge/terrain/grid.hpp>

#include <cmath>

namespace Tge::Terrain
{
//////////////////////////////////////////////////////////////////////////
double GetHills(double const x, double const z)
{
	return 12.0 * std::sin(0.1 * x) * std::cos(0.125 * z);
}

//////////////////////////////////////////////////////////////////////////
double GetRamp(double const x, double const z)
{
	return 0.3 * x - 0.1 * z;
}

//////////////////////////////////////////////////////////////////////////
STile MakeTile(TGround const& ground, STilePlace const& where)
{
	STile tile{ .place = where.place, .level = where.level, .heights = {}, .holes = {} };

	for (uint32_t i{ 0u }; i < SamplesPerTile; ++i)
	{
		Math::IVec2 const sample{ static_cast<int32_t>(i % SamplesPerSide), static_cast<int32_t>(i / SamplesPerSide) };
		Math::DVec2 const steps{ (where.place * static_cast<int32_t>(QuadsPerTile) + sample) * static_cast<int32_t>(1u << where.level) };
		Math::DVec2 const place{ steps * static_cast<double>(Spacing) };
		double const      height{ (ground(place.x, place.y) - static_cast<double>(HeightOffset)) / static_cast<double>(HeightStep) };

		tile.heights.emplace_back(static_cast<uint16_t>(std::lround(height)));
	}

	return tile;
}

//////////////////////////////////////////////////////////////////////////
STerrainData MakeTerrain(TGround const& ground, std::span<STilePlace const> const places)
{
	STerrainData data{ .spacing = Spacing, .heightOffset = HeightOffset, .heightStep = HeightStep, .tiles = {} };

	for (STilePlace const& where : places)
	{
		data.tiles.emplace_back(MakeTile(ground, where));
	}

	return data;
}

//////////////////////////////////////////////////////////////////////////
std::vector<STilePlace> GetTwoSizes()
{
	std::vector<STilePlace> places;

	for (int32_t z{ -1 }; z <= 1; ++z)
	{
		for (int32_t x{ -1 }; x <= 1; ++x)
		{
			if (x == 0 && z == 0)
			{
				for (Math::IVec2 const& place : { Math::IVec2{ 0, 0 }, Math::IVec2{ 1, 0 }, Math::IVec2{ 0, 1 }, Math::IVec2{ 1, 1 } })
				{
					places.emplace_back(place, 0u);
				}
			}
			else
			{
				places.emplace_back(Math::IVec2{ x, z }, 1u);
			}
		}
	}

	return places;
}
} // namespace Tge::Terrain
