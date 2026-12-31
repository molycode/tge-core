#include "ground.hpp"

#include <tge/index.hpp>
#include <tge/math/types.hpp>
#include <tge/terrain/grid.hpp>
#include <tge/terrain/height_field.hpp>
#include <tge/terrain/holes.hpp>
#include <tge/terrain/level_gaps.hpp>
#include <tge/terrain/node.hpp>
#include <tge/terrain/terrain_data.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace Tge::Terrain
{
namespace
{
//////////////////////////////////////////////////////////////////////////
// Hills with bumps that only the finest levels have, and a cliff.
double GetRagged(double const x, double const z)
{
	return GetHills(x, z) + 1.5 * std::sin(2.1 * x + 0.7 * z) * std::cos(1.9 * z - 0.4 * x) + ((x + 0.4 * z > 11.0) ? 20.0 : 0.0);
}

//////////////////////////////////////////////////////////////////////////
// Of a node's own ground at a place, m from the terrain's origin, on the triangle there.
double GetOwnHeight(CHeightField const& field, SNode const& node, Math::DVec2 const& place)
{
	double const      quad{ static_cast<double>(field.GetSpacing()) * static_cast<double>(1u << node.tile.level) };
	Math::DVec2 const at{ place / quad - Math::DVec2{ node.tile.place } * static_cast<double>(QuadsPerTile) };
	Math::UVec2 const first{ glm::min(Math::UVec2{ glm::max(at, Math::DVec2{ 0.0 }) }, Math::UVec2{ QuadsPerTile - 1u }) };
	Math::DVec2 const within{ at - Math::DVec2{ first } };

	auto const sampleAt = [&](uint32_t const x, uint32_t const z) { return static_cast<double>(field.GetHeightOf(node.tile.heights[size_t{ first.y + z } * SamplesPerSide + first.x + x])); };

	double const mostX{ sampleAt(1u, 0u) };
	double const mostZ{ sampleAt(0u, 1u) };

	return (within.x + within.y <= 1.0) ? sampleAt(0u, 0u) + within.x * (mostX - sampleAt(0u, 0u)) + within.y * (mostZ - sampleAt(0u, 0u))
	                                    : sampleAt(1u, 1u) + (1.0 - within.x) * (mostZ - sampleAt(1u, 1u)) + (1.0 - within.y) * (mostX - sampleAt(1u, 1u));
}
} // namespace

// Of every node with finer ones, at places all over it; and it is a bound that says something: where the ground is level it is none.
// Negative controls: the child's own gaps left out of findGap; a quad's furthest corner taken for its nearest.
//////////////////////////////////////////////////////////////////////////
TEST(LevelGaps, TheFinestGroundLiesNoFurtherOffThanTheySay)
{
	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain(GetRagged, GetTwoSizes())).has_value());

	std::mt19937                           random{ 5u };
	std::uniform_real_distribution<double> within{ 0.0, 1.0 };
	double const                           step{ static_cast<double>(field.GetHeightStep()) };
	uint32_t                               numNodes{ 0u };
	double                                 closestOver{ std::numeric_limits<double>::max() };
	double                                 closestUnder{ closestOver };

	for (SNode const& node : field.GetNodes())
	{
		ASSERT_EQ(node.pGaps == nullptr, node.isLeaf);

		if (!node.isLeaf)
		{
			double const quad{ static_cast<double>(field.GetSpacing()) * static_cast<double>(1u << node.tile.level) };
			++numNodes;

			for (uint32_t i{ 0u }; i < 20'000u; ++i)
			{
				Math::DVec2 const          at{ Math::DVec2{ within(random), within(random) } * static_cast<double>(QuadsPerTile) };
				Math::DVec2 const          place{ (Math::DVec2{ node.tile.place } * static_cast<double>(QuadsPerTile) + at) * quad };
				std::optional<SGroundHeight> const finest{ field.FindHeight(Math::Vec2{ place }) };
				Math::UVec2 const          of{ glm::min(Math::UVec2{ at }, Math::UVec2{ QuadsPerTile - 1u }) };
				size_t const               index{ size_t{ of.y } * QuadsPerTile + of.x };

				if (finest.has_value() && !IsHole(node.tile, of.x, of.y))
				{
					double const over{ static_cast<double>(finest->height) - GetOwnHeight(field, node, place) };
					double const spareOver{ 0.5 * step * static_cast<double>(GetHalfSteps(node.pGaps->over[index])) - over };
					double const spareUnder{ 0.5 * step * static_cast<double>(GetHalfSteps(node.pGaps->under[index])) + over };

					closestOver  = std::min(closestOver, spareOver);
					closestUnder = std::min(closestUnder, spareUnder);

					ASSERT_GE(finest->height, field.GetHeightOf(node.pGaps->lowest[index]) - 1.0e-3f);
					ASSERT_LE(finest->height, field.GetHeightOf(node.pGaps->highest[index]) + 1.0e-3f);
				}
			}
		}
	}

	EXPECT_GT(numNodes, 4u);
	EXPECT_GE(closestOver, -1.0e-3);
	EXPECT_GE(closestUnder, -1.0e-3);
	EXPECT_LT(closestOver, 0.01);
	EXPECT_LT(closestUnder, 0.01);
}

// A plain has none, however many levels lie over it.
//////////////////////////////////////////////////////////////////////////
TEST(LevelGaps, OfLevelGroundThereAreNone)
{
	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain([](double, double) { return 3.0; }, GetTwoSizes())).has_value());

	SNode const& root{ field.GetNode(field.GetFirstRoot()) };
	ASSERT_NE(root.pGaps, nullptr);

	EXPECT_TRUE(std::ranges::all_of(root.pGaps->over, [](uint16_t const gap) { return gap == 0u; }));
	EXPECT_TRUE(std::ranges::all_of(root.pGaps->under, [](uint16_t const gap) { return gap == 0u; }));
}

// Over all the heights there are a gap is more half steps than 16 bits hold: it is said to be as far as any may be, and never less than it is.
// Negative control: the most without its case in GetHalfSteps.
//////////////////////////////////////////////////////////////////////////
TEST(LevelGaps, AGapWithoutRoomIsAsFarAsAnyMayBe)
{
	STerrainData data{ .spacing = Spacing, .heightOffset = 0.0f, .heightStep = 0.01f, .tiles = {} };

	for (Math::IVec2 const& place : { Math::IVec2{ 0, 0 }, Math::IVec2{ 1, 0 }, Math::IVec2{ 0, 1 }, Math::IVec2{ 1, 1 }, Math::IVec2{ 2, 0 } })
	{
		STile& tile{ data.tiles.emplace_back() };
		tile.place = place;
		tile.heights.assign(SamplesPerTile, uint16_t{ 0u });
	}

	// A needle on an odd sample, which no coarser level has.
	constexpr uint32_t Needle{ 65u };
	data.tiles[0].heights[size_t{ Needle } * SamplesPerSide + Needle] = std::numeric_limits<uint16_t>::max();

	CHeightField field;
	ASSERT_TRUE(field.Initialize(std::move(data)).has_value());

	SNode const&   parent{ field.GetNode(field.GetNode(field.FindNode(0u, Math::IVec2{ 0 })).parent) };
	uint16_t const over{ parent.pGaps->over[size_t{ Needle / 2u } * QuadsPerTile + Needle / 2u] };

	EXPECT_EQ(over, MostGap);
	EXPECT_EQ(GetHalfSteps(over), 2 * std::numeric_limits<uint16_t>::max());

	std::array<int32_t, SamplesPerSide> spread{};
	SpreadGaps(parent.pGaps->over, Needle / 2u, spread);
	EXPECT_EQ(spread[Needle / 2u], 2 * std::numeric_limits<uint16_t>::max());
	EXPECT_EQ(spread[Needle / 2u + 1u], 2 * std::numeric_limits<uint16_t>::max());
	EXPECT_EQ(spread[Needle / 2u + 2u], 0);
}
} // namespace Tge::Terrain
