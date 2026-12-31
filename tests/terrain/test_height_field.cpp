#include "ground.hpp"

#include <tge/math/functions.hpp>
#include <tge/terrain/grid.hpp>
#include <tge/terrain/height_field.hpp>
#include <tge/terrain/terrain_index.hpp>
#include <tge/terrain/node_count.hpp>
#include <tge/terrain/side.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace Tge::Terrain
{
namespace
{
// A side of the terrain of GetTwoSizes, m.
constexpr float Least{ -128.0f };
constexpr float Most{ 256.0f };

//////////////////////////////////////////////////////////////////////////
SNode const* FindNode(CHeightField const& field, Math::IVec2 const& place, uint32_t const level)
{
	auto const nodes{ field.GetNodes() };
	auto const      found{ std::ranges::find_if(nodes, [&](SNode const& node) { return node.tile.place == place && node.tile.level == level; }) };

	return (found != nodes.end()) ? &*found : nullptr;
}

//////////////////////////////////////////////////////////////////////////
void CutHole(STile& tile, uint32_t const x, uint32_t const z)
{
	tile.holes.resize(HoleWordsPerTile);
	tile.holes[z * HoleWordsPerRow + x / 32u] |= 1u << (x % 32u);
}

//////////////////////////////////////////////////////////////////////////
bool HasHole(STile const& tile, uint32_t const x, uint32_t const z)
{
	return !tile.holes.empty() && ((tile.holes[z * HoleWordsPerRow + x / 32u] >> (x % 32u)) & 1u) != 0u;
}

//////////////////////////////////////////////////////////////////////////
std::string WhyRefused(STerrainData&& data)
{
	CHeightField field;
	auto const   result{ field.Initialize(std::move(data)) };

	return result.has_value() ? std::string{} : result.error();
}

} // namespace

// Between its samples, 0.5 and 1 m apart, a hill bends away from its triangles by less than a quarter of the spacing's square times
// its sharpest bend, 0.19 a metre.
// Negative control: GetSlope's further triangle taken for both.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, StandsAsHighAsItsGround)
{
	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain(GetHills, GetTwoSizes())).has_value());

	std::mt19937                          random{ 7u };
	std::uniform_real_distribution<float> along{ Least, Most };
	double                                worst{ 0.0 };

	for (uint32_t i{ 0u }; i < 20'000u; ++i)
	{
		Math::Vec2 const           place{ along(random), along(random) };
		std::optional<SGroundHeight> const height{ field.FindHeight(place) };

		ASSERT_TRUE(height.has_value()) << place.x << ", " << place.y;
		worst = std::max(worst, std::abs(static_cast<double>(height->height) - GetHills(static_cast<double>(place.x), static_cast<double>(place.y))));
	}

	EXPECT_LT(worst, 0.25 * 0.19 + static_cast<double>(HeightStep));
}

//////////////////////////////////////////////////////////////////////////
TEST(HeightField, HasNoHeightBesideItsTiles)
{
	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain(GetRamp, GetTwoSizes())).has_value());

	for (Math::Vec2 const& place : { Math::Vec2{ Least - 0.1f, 3.0f }, Math::Vec2{ 3.0f, Most + 0.1f }, Math::Vec2{ 1.0e9f, 0.0f } })
	{
		EXPECT_FALSE(field.FindHeight(place).has_value()) << place.x << ", " << place.y;
	}
}

// Of every level, and over the borders of its nodes: a hill's slope over two quads is off its own by the square of a quad's size.
// Negative control: heightAt without its neighbours.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, ItsNormalsAreTheGrounds)
{
	constexpr double HalfAStep{ 0.5 / 127.0 };

	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain(GetHills, GetTwoSizes())).has_value());

	for (uint32_t level{ 0u }; level < 3u; ++level)
	{
		double const quad{ static_cast<double>(Spacing) * static_cast<double>(1u << level) };
		double       worst{ 0.0 };

		for (SNode const& node : field.GetNodes())
		{
			for (uint32_t i{ 0u }; i < SamplesPerTile && node.tile.level == level; ++i)
			{
				Math::DVec2 const place{ (Math::DVec2{ node.tile.place } * 128.0 + Math::DVec2{ i % SamplesPerSide, i / SamplesPerSide }) * quad };
				bool const        isAmid{ std::min(place.x, place.y) > static_cast<double>(Least) + 0.1 && std::max(place.x, place.y) < static_cast<double>(Most) - 0.1 };

				// Where level 0 ends it has nothing beyond to lean on, and is drawn as level 1.
				bool const isEdgeOfFinest{ level == 0u && (std::min(place.x, place.y) < 0.1 || std::max(place.x, place.y) > 127.9) };

				if (isAmid && !isEdgeOfFinest)
				{
					Math::DVec2 const slope{ 1.2 * std::cos(0.1 * place.x) * std::cos(0.125 * place.y), -1.5 * std::sin(0.1 * place.x) * std::sin(0.125 * place.y) };
					Math::DVec3 const normal{ glm::normalize(Math::DVec3{ -slope.x, 1.0, -slope.y }) };

					worst = std::max({ worst, std::abs(static_cast<double>(node.normals[i].x) / 127.0 - normal.x),
					                   std::abs(static_cast<double>(node.normals[i].z) / 127.0 - normal.z) });
				}
			}
		}

		EXPECT_GT(worst, 0.0) << "No normal of level " << level << " was looked at";
		EXPECT_LT(worst, 0.004 * quad * quad + 0.003 + HalfAStep) << "Level " << level;
	}
}

// A level melts into the next by these very samples.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, AParentHasEverySecondSampleOfItsChildren)
{
	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain(GetHills, GetTwoSizes())).has_value());

	SNode const* const pParent{ FindNode(field, Math::IVec2{ 0, 0 }, 1u) };
	SNode const* const pChild{ FindNode(field, Math::IVec2{ 1, 1 }, 0u) };
	ASSERT_NE(pParent, nullptr);
	ASSERT_NE(pChild, nullptr);
	EXPECT_FALSE(pParent->isLeaf);

	for (uint32_t z{ 0u }; z <= 64u; ++z)
	{
		for (uint32_t x{ 0u }; x <= 64u; ++x)
		{
			ASSERT_EQ(pParent->tile.heights[(64u + z) * SamplesPerSide + 64u + x], pChild->tile.heights[2u * z * SamplesPerSide + 2u * x]) << x << ", " << z;
		}
	}
}

// Whoever draws a tile has it meet the coarser one there.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, ATileKnowsTheSidesWhereTheGroundIsCoarser)
{
	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain(GetRamp, GetTwoSizes())).has_value());

	auto const sideBit = [](ESide const side) { return 1u << std::to_underlying(side); };

	EXPECT_EQ(FindNode(field, Math::IVec2{ 0, 0 }, 0u)->coarserSides, sideBit(ESide::LeastX) | sideBit(ESide::LeastZ));
	EXPECT_EQ(FindNode(field, Math::IVec2{ 1, 1 }, 0u)->coarserSides, sideBit(ESide::MostX) | sideBit(ESide::MostZ));
	EXPECT_EQ(FindNode(field, Math::IVec2{ 1, 0 }, 1u)->coarserSides, 0u) << "Beside finer ground";
	EXPECT_EQ(FindNode(field, Math::IVec2{ -1, -1 }, 1u)->coarserSides, 0u) << "At the terrain's edge";
}

// Beside a hole's end too, where the finer tile lacks one of the heights to put its own between.
// Negative controls: StraightenEdges left out; findShared never asking the coarser tile.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, TilesOfTwoSizesMeetWithoutAStep)
{
	STerrainData data{ MakeTerrain(GetHills, GetTwoSizes()) };

	for (STile& tile : data.tiles)
	{
		// Three quads long from an even sample on, and from an odd one, on the finer side of the border alone.
		for (uint32_t i{ 0u }; i < 3u && tile.level == 0u && tile.place.x == 1; ++i)
		{
			CutHole(tile, QuadsPerTile - 1u, 40u + i);
			CutHole(tile, QuadsPerTile - 1u, 71u + i);
		}
	}

	CHeightField field;
	auto const   result{ field.Initialize(std::move(data)) };
	ASSERT_TRUE(result.has_value()) << result.error();

	constexpr float Border{ 128.0f };
	float           worst{ 0.0f };
	uint32_t        numHeights{ 0u };

	for (float z{ 0.25f }; z < Border; z += 0.25f)
	{
		std::optional<SGroundHeight> const finer{ field.FindHeight(Math::Vec2{ std::nextafter(Border, 0.0f), z }) };

		if (finer.has_value())
		{
			worst = std::max(worst, std::abs(finer->height - field.FindHeight(Math::Vec2{ Border, z }).value().height));
			++numHeights;
		}
	}

	EXPECT_GT(numHeights, 480u);
	EXPECT_LT(worst, HeightStep);
}

// The box a patch is culled by, with a peak on the very corner of four patches.
// Negative control: a quad's corner at its most x and z left out.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, APatchKnowsItsLowestAndHighestSample)
{
	auto const withPeak = [](double const x, double const z) { return GetHills(x, z) + ((x == 16.0 && z == 16.0) ? 20.0 : 0.0); };

	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain(withPeak, GetTwoSizes())).has_value());

	for (SNode const& node : field.GetNodes())
	{
		for (uint32_t index{ 0u }; index < PatchesPerTile && node.isLeaf; ++index)
		{
			uint16_t lowest{ 65535u };
			uint16_t highest{ 0u };

			for (uint32_t i{ 0u }; i < (QuadsPerPatch + 1u) * (QuadsPerPatch + 1u); ++i)
			{
				uint32_t const x{ (index % PatchesPerSide) * QuadsPerPatch + i % (QuadsPerPatch + 1u) };
				uint32_t const z{ (index / PatchesPerSide) * QuadsPerPatch + i / (QuadsPerPatch + 1u) };
				lowest  = std::min(lowest, node.tile.heights[z * SamplesPerSide + x]);
				highest = std::max(highest, node.tile.heights[z * SamplesPerSide + x]);
			}

			ASSERT_EQ(node.patches[index].lowest, lowest);
			ASSERT_EQ(node.patches[index].highest, highest);
		}
	}
}

// Against the finest ground at each of its samples: hills with a few peaks that only the finest have, and waves across the edge where a quad's
// triangles meet.
// Negative controls: the child's own error left out; half of what the two are apart; the quad's other diagonal.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, ANodeLiesNoFurtherFromTheFinestGroundThanItSays)
{
	TGround const withPeaks = [](double const x, double const z)
	{
		return GetHills(x, z) + ((std::fmod(x - 3.5, 37.0) == 0.0 && std::fmod(z - 11.5, 41.0) == 0.0) ? 9.0 : 0.0);
	};
	TGround const waves = [](double const x, double const z) { return 2.0 * std::sin(0.4 * (x - z)); };

	for (TGround const& ground : { withPeaks, waves })
	{
		CHeightField field;
		ASSERT_TRUE(field.Initialize(MakeTerrain(ground, GetTwoSizes())).has_value());

		uint32_t numCoarser{ 0u };

		for (SNode const& node : field.GetNodes())
		{
			Math::Vec2 const least{ Math::Vec2{ node.tile.place } * (Spacing * static_cast<float>(QuadsPerTile << node.tile.level)) };
			uint32_t const   samplesPerQuad{ 1u << node.tile.level };
			uint32_t const   samplesPerSide{ QuadsPerTile * samplesPerQuad };
			float            furthest{ 0.0f };

			for (uint32_t i{ 0u }; i < samplesPerSide * samplesPerSide; ++i)
			{
				Math::UVec2 const          sample{ i % samplesPerSide, i / samplesPerSide };
				Math::UVec2 const          corner{ sample / samplesPerQuad };
				Math::Vec2 const           within{ Math::Vec2{ sample % samplesPerQuad } / static_cast<float>(samplesPerQuad) };
				std::optional<SGroundHeight> const finest{ field.FindHeight(least + Math::Vec2{ sample } * Spacing) };

				auto const heightAt = [&](uint32_t const x, uint32_t const z) { return field.GetHeightOf(node.tile.heights[(corner.y + z) * SamplesPerSide + corner.x + x]); };

				if (finest.has_value())
				{
					bool const  isFurther{ within.x + within.y > 1.0f };
					float const at{ isFurther ? heightAt(1u, 1u) : heightAt(0u, 0u) };
					float const alongX{ isFurther ? (1.0f - within.x) * (heightAt(0u, 1u) - at) : within.x * (heightAt(1u, 0u) - at) };
					float const alongZ{ isFurther ? (1.0f - within.y) * (heightAt(1u, 0u) - at) : within.y * (heightAt(0u, 1u) - at) };
					furthest = std::max(furthest, std::abs(at + alongX + alongZ - finest->height));
				}
			}

			EXPECT_LE(furthest, node.error + 1e-4f) << "of level " << node.tile.level;
			EXPECT_LE(node.error, 2.0f * furthest + 1e-4f) << "of level " << node.tile.level;
			numCoarser += node.isLeaf ? 0u : 1u;
		}

		EXPECT_GE(numCoarser, 3u);
	}
}

//////////////////////////////////////////////////////////////////////////
TEST(HeightField, HasNoHeightInAHole)
{
	STerrainData data{ MakeTerrain(GetRamp, std::array{ STilePlace{} }) };
	CutHole(data.tiles.front(), 40u, 7u);

	CHeightField field;
	ASSERT_TRUE(field.Initialize(std::move(data)).has_value());

	EXPECT_FALSE(field.FindHeight(Math::Vec2{ 40.5f, 7.5f } * Spacing).has_value());
	EXPECT_TRUE(field.FindHeight(Math::Vec2{ 39.5f, 7.5f } * Spacing).has_value());
	EXPECT_TRUE(field.FindHeight(Math::Vec2{ 40.5f, 8.5f } * Spacing).has_value());
}

// Of its four finer ones.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, ACoarserQuadIsAHoleWhereHalfOfItIs)
{
	STerrainData data{ MakeTerrain(GetRamp, GetTwoSizes()) };
	STile&       tile{ *std::ranges::find_if(data.tiles, [](STile const& each) { return each.level == 0u && each.place == Math::IVec2{ 0 }; }) };
	CutHole(tile, 20u, 30u);
	CutHole(tile, 21u, 31u);
	CutHole(tile, 50u, 60u);

	CHeightField field;
	ASSERT_TRUE(field.Initialize(std::move(data)).has_value());

	SNode const* const pParent{ FindNode(field, Math::IVec2{ 0, 0 }, 1u) };
	ASSERT_NE(pParent, nullptr);
	EXPECT_TRUE(HasHole(pParent->tile, 10u, 15u));
	EXPECT_FALSE(HasHole(pParent->tile, 25u, 30u)) << "One of its four alone is missing";
	EXPECT_TRUE(pParent->patches[0].hasHoles);
	EXPECT_FALSE(pParent->patches[1].hasHoles);
}

// Tools leave what they like there. Negative controls: FillHoles left out; HasGroundAt always true.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, WhatLiesUnderAHoleIsNowhereSeen)
{
	STerrainData data{ MakeTerrain([](double, double) { return 5.0; }, GetTwoSizes()) };

	for (STile& tile : data.tiles)
	{
		for (Math::UVec2 const& corner : { Math::UVec2{ 0u, 0u }, Math::UVec2{ 122u, 122u }, Math::UVec2{ 122u, 50u }, Math::UVec2{ 61u, 0u }, Math::UVec2{ 31u, 71u } })
		{
			for (uint32_t i{ 0u }; i < 36u; ++i)
			{
				CutHole(tile, corner.x + i % 6u, corner.y + i / 6u);
			}
		}

		for (uint32_t i{ 0u }; i < SamplesPerTile; ++i)
		{
			uint32_t const x{ i % SamplesPerSide };
			uint32_t const z{ i / SamplesPerSide };
			bool const     isTouched{ (x > 0u && z > 0u && !HasHole(tile, x - 1u, z - 1u)) || (x < QuadsPerTile && z > 0u && !HasHole(tile, x, z - 1u))
				                      || (x > 0u && z < QuadsPerTile && !HasHole(tile, x - 1u, z)) || (x < QuadsPerTile && z < QuadsPerTile && !HasHole(tile, x, z)) };

			tile.heights[i] = isTouched ? tile.heights[i] : static_cast<uint16_t>(977u * i + static_cast<uint32_t>(tile.place.x));
		}
	}

	CHeightField field;
	auto const   result{ field.Initialize(std::move(data)) };
	ASSERT_TRUE(result.has_value()) << result.error();

	uint32_t numQuads{ 0u };
	uint32_t numWrong{ 0u };

	for (SNode const& node : field.GetNodes())
	{
		for (uint32_t i{ 0u }; i < QuadsPerTile * QuadsPerTile; ++i)
		{
			uint32_t const x{ i % QuadsPerTile };
			uint32_t const z{ i / QuadsPerTile };

			for (uint32_t corner{ 0u }; corner < 4u && !HasHole(node.tile, x, z); ++corner)
			{
				uint32_t const sample{ (z + (corner >> 1u)) * SamplesPerSide + x + (corner & 1u) };

				numWrong += (node.tile.heights[sample] == 22'500u && node.normals[sample] == SPackedNormal{}) ? 0u : 1u;
				++numQuads;
			}
		}
	}

	EXPECT_GT(numQuads, 100'000u);
	EXPECT_EQ(numWrong, 0u);

	// And under the hole itself, where the corners at its rim melt to.
	for (SNode const& node : field.GetNodes())
	{
		EXPECT_TRUE(std::ranges::all_of(node.tile.heights, [](uint16_t const height) { return height == 22'500u; })) << "Level " << node.tile.level;
	}
}

// A coarser level closes a small hole, and what is drawn there is shaded by the finest samples.
// Negative control: FindNormals without SpreadOverHoles.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, UnderAHoleItLeansAsAtItsRim)
{
	STerrainData data{ MakeTerrain(GetRamp, GetTwoSizes()) };

	for (STile& tile : data.tiles)
	{
		for (uint32_t i{ 0u }; i < 100u; ++i)
		{
			CutHole(tile, 40u + i % 10u, 60u + i / 10u);
		}
	}

	CHeightField field;
	ASSERT_TRUE(field.Initialize(std::move(data)).has_value());

	for (SNode const& node : field.GetNodes())
	{
		if (node.tile.level == 0u)
		{
			SPackedNormal const rim{ node.normals[64u * SamplesPerSide + 38u] };

			EXPECT_NE(rim, SPackedNormal{});
			EXPECT_EQ(node.normals[65u * SamplesPerSide + 45u], rim);
		}
	}
}

// A part of the terrain without tiles beside one with them, whose first tile is the last its parent asks.
// Negative control: a child's sample taken whether it has ground there or not.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, ACoarserLevelTakesNoHeightFromWhereNothingIs)
{
	CHeightField field;
	auto const   result{ field.Initialize(MakeTerrain(GetHills, std::array{ STilePlace{ { 0, 0 } }, STilePlace{ { 1, 0 } }, STilePlace{ { 0, 1 } }, STilePlace{ { 1, 1 } },
	                                                                        STilePlace{ { 3, 1 } }, STilePlace{ { 2, 3 } }, STilePlace{ { 6, 0 } }, STilePlace{ { 7, 7 } } })) };
	ASSERT_TRUE(result.has_value()) << result.error();
	ASSERT_GE(field.GetNumLevels(), 3u);

	double worst{ 0.0 };

	for (SNode const& node : field.GetNodes())
	{
		double const quad{ static_cast<double>(Spacing) * static_cast<double>(1u << node.tile.level) };

		for (uint32_t i{ 0u }; i < QuadsPerTile * QuadsPerTile; ++i)
		{
			for (uint32_t corner{ 0u }; corner < 4u && !HasHole(node.tile, i % QuadsPerTile, i / QuadsPerTile); ++corner)
			{
				Math::UVec2 const sample{ i % QuadsPerTile + (corner & 1u), i / QuadsPerTile + (corner >> 1u) };
				Math::DVec2 const place{ (Math::DVec2{ node.tile.place } * 128.0 + Math::DVec2{ sample }) * quad };
				double const      height{ static_cast<double>(field.GetHeightOf(node.tile.heights[sample.y * SamplesPerSide + sample.x])) };

				worst = std::max(worst, std::abs(height - GetHills(place.x, place.y)));
			}
		}
	}

	EXPECT_LT(worst, static_cast<double>(HeightStep));
}

//////////////////////////////////////////////////////////////////////////
TEST(HeightField, WhereNoTileLiesACoarserLevelHasNoGround)
{
	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain(GetRamp, std::array{ STilePlace{ { 0, 0 } }, STilePlace{ { 1, 0 } }, STilePlace{ { 2, 0 } }, STilePlace{ { 3, 0 } },
	                                                              STilePlace{ { 4, 0 } } })).has_value());

	SNode const* const pParent{ FindNode(field, Math::IVec2{ 0, 0 }, 1u) };
	ASSERT_NE(pParent, nullptr);
	EXPECT_FALSE(pParent->patches[0].isEmpty);
	EXPECT_FALSE(pParent->patches[7].isEmpty);
	EXPECT_TRUE(pParent->patches[8].isEmpty);
	EXPECT_TRUE(pParent->patches[15].isEmpty);
}

// Ragged shores of tiles over four levels: every corner drawn is the ground's, every link leads back, and each box holds what is under it.
// Negative controls: a child's sample taken without asking for its ground; a parent's highest without its children's.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, ARaggedTerrainIsWholeAtEveryLevel)
{
	std::mt19937 random{ 23u };

	for (uint32_t round{ 0u }; round < 5u; ++round)
	{
		std::vector<STilePlace> places;

		for (int32_t i{ 0 }; i < 49; ++i)
		{
			if (random() % 100u < 65u)
			{
				places.emplace_back(Math::IVec2{ i % 7 - 3, i / 7 - 2 }, 0u);
			}
		}

		CHeightField field;
		auto const   result{ field.Initialize(MakeTerrain(GetHills, places)) };
		ASSERT_TRUE(result.has_value()) << "Round " << round << ": " << result.error();

		auto const nodes{ field.GetNodes() };
		double          worst{ 0.0 };

		for (uint32_t index{ 0u }; index < nodes.size(); ++index)
		{
			SNode const& node{ nodes[index] };
			double const quad{ static_cast<double>(Spacing) * static_cast<double>(1u << node.tile.level) };

			for (uint32_t i{ 0u }; i < QuadsPerTile * QuadsPerTile; ++i)
			{
				for (uint32_t corner{ 0u }; corner < 4u && !HasHole(node.tile, i % QuadsPerTile, i / QuadsPerTile); ++corner)
				{
					Math::UVec2 const sample{ i % QuadsPerTile + (corner & 1u), i / QuadsPerTile + (corner >> 1u) };
					Math::DVec2 const place{ (Math::DVec2{ node.tile.place } * 128.0 + Math::DVec2{ sample }) * quad };
					uint16_t const    height{ node.tile.heights[sample.y * SamplesPerSide + sample.x] };

					worst = std::max(worst, std::abs(static_cast<double>(field.GetHeightOf(height)) - GetHills(place.x, place.y)));
					ASSERT_TRUE(height >= node.lowest && height <= node.highest);
				}
			}

			for (uint32_t const child : node.children)
			{
				if (child != InvalidIndex)
				{
					ASSERT_EQ(nodes[child].parent, index);
					ASSERT_TRUE(node.lowest <= nodes[child].lowest && node.highest >= nodes[child].highest);
				}
			}
		}

		ASSERT_LT(worst, static_cast<double>(HeightStep)) << "Round " << round;
	}
}

//////////////////////////////////////////////////////////////////////////
TEST(HeightField, ItsBoxIsItsTilesAndTheirHeights)
{
	CHeightField field;
	auto const   ramp = [](double const x, double const z) { return 0.1 * x - 0.05 * z; };
	ASSERT_TRUE(field.Initialize(MakeTerrain(ramp, GetTwoSizes())).has_value());

	Math::CAABB const& bounds{ field.GetBounds() };
	EXPECT_EQ(Math::Vec2(bounds.min.x, bounds.min.z), Math::Vec2(Least));
	EXPECT_EQ(Math::Vec2(bounds.max.x, bounds.max.z), Math::Vec2(Most));
	EXPECT_NEAR(bounds.min.y, ramp(static_cast<double>(Least), static_cast<double>(Most)), 0.001);
	EXPECT_NEAR(bounds.max.y, ramp(static_cast<double>(Most), static_cast<double>(Least)), 0.001);
}

// Two plains 200 m apart in height with nothing between them, whose coarser nodes meet there, and two tiles missing side by side.
// Negative controls: findHeight without asking for ground; the row between two missing tiles left at 0.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, BesideNothingAPlainStaysLevel)
{
	CHeightField field;
	auto const   ground = [](double const x, double) { return (x < 150.0) ? 10.0 : 60.0; };
	ASSERT_TRUE(field.Initialize(MakeTerrain(ground, std::array{ STilePlace{ { 1, 0 } }, STilePlace{ { 1, 1 } }, STilePlace{ { 1, 2 } }, STilePlace{ { 1, 3 } }, STilePlace{ { 3, 0 } },
	                                                             STilePlace{ { 3, 1 } }, STilePlace{ { 3, 2 } }, STilePlace{ { 3, 3 } } })).has_value());

	uint32_t numWrong{ 0u };

	for (SNode const& node : field.GetNodes())
	{
		numWrong += static_cast<uint32_t>(std::ranges::count_if(node.normals, [](SPackedNormal const& normal) { return normal != SPackedNormal{}; }));
	}

	EXPECT_EQ(numWrong, 0u);
}

// Negative control: what was read left in it.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, OnceRefusedItIsEmptyAndTakesOther)
{
	CHeightField field;
	EXPECT_FALSE(field.Initialize(MakeTerrain(GetRamp, std::array{ STilePlace{ { 0, 0 }, 0u }, STilePlace{ { 0, 0 }, 1u } })).has_value());
	EXPECT_TRUE(field.GetNodes().empty());
	EXPECT_FALSE(field.FindHeight(Math::Vec2{ 3.0f, 3.0f }).has_value());
	EXPECT_FALSE(field.Raycast(Math::SRay{ .origin = Math::Vec3{ 3.0f, 90.0f, 3.0f }, .direction = Math::Vec3Down }, 200.0f).has_value());

	EXPECT_TRUE(field.Initialize(MakeTerrain(GetRamp, std::array{ STilePlace{ { 5, 5 } } })).has_value());
	EXPECT_TRUE(field.Initialize(MakeTerrain(GetRamp, std::array{ STilePlace{ { 0, 0 } } })).has_value()) << "Another in place of the first";
	EXPECT_EQ(field.GetNodes().size(), 1u);
}

//////////////////////////////////////////////////////////////////////////
TEST(HeightField, RefusesMoreNodesThanItMayHave)
{
	// So far apart that each has a tile of its own over it at twelve levels.
	constexpr int32_t Apart{ 2048 };
	constexpr int32_t NumPerSide{ 105 };

	STerrainIndex index{ .spacing = Spacing, .heightOffset = HeightOffset, .heightStep = HeightStep, .nodes = {}, .contents = {} };

	for (int32_t i{ 0 }; i < NumPerSide * NumPerSide; ++i)
	{
		index.nodes.emplace_back(STerrainIndex::SEntry{ .place = Apart * (Math::IVec2{ i % NumPerSide, i / NumPerSide } - NumPerSide / 2), .isLeaf = true });
	}

	std::string const why{ CHeightField{}.Initialize(index).error_or("") };
	EXPECT_NE(why.find(std::to_string(MaxNodes)), std::string::npos) << why;
}

//////////////////////////////////////////////////////////////////////////
TEST(HeightField, MayHaveMoreNodesThanATextureHasLayers)
{
	constexpr int32_t NumPerSide{ 40 };

	STerrainData data{ .spacing = Spacing, .heightOffset = HeightOffset, .heightStep = HeightStep, .tiles = {} };

	for (int32_t i{ 0 }; i < NumPerSide * NumPerSide; ++i)
	{
		STile& tile{ data.tiles.emplace_back() };
		tile.place = Math::IVec2{ i % NumPerSide, i / NumPerSide };
		tile.heights.assign(SamplesPerTile, uint16_t{ 1'000u });
	}

	data.tiles.back().heights[SamplesPerTile / 2u] = 3'000u;

	CHeightField field;

	ASSERT_EQ(field.Initialize(std::move(data)).error_or(""), "");
	EXPECT_GT(field.GetNodes().size(), 2048u);

	float const last{ (static_cast<float>(NumPerSide) - 0.5f) * static_cast<float>(QuadsPerTile) * Spacing };
	EXPECT_NEAR(field.FindHeight(Math::Vec2{ last }).value_or(SGroundHeight{}).height, HeightOffset + 3'000.0f * HeightStep, 1.0e-3f);
}

//////////////////////////////////////////////////////////////////////////
TEST(HeightField, HasAsManyNodesAsAreCountedBeforehand)
{
	struct SRectangle final
	{
		Math::IVec2 least{ 0 };
		Math::IVec2 most{ 0 };
	};

	for (auto const& [least, most] : { SRectangle{ { 0, 0 }, { 1, 1 } }, SRectangle{ { -1, -1 }, { 1, 1 } }, SRectangle{ { -2, -2 }, { 2, 2 } }, SRectangle{ { -3, -3 }, { 3, 3 } },
	                                   SRectangle{ { 1, 0 }, { 6, 2 } }, SRectangle{ { -5, 3 }, { 2, 4 } }, SRectangle{ { 7, -9 }, { 8, -1 } } })
	{
		std::vector<STilePlace> places;

		for (int32_t z{ least.y }; z < most.y; ++z)
		{
			for (int32_t x{ least.x }; x < most.x; ++x)
			{
				places.emplace_back(Math::IVec2{ x, z }, 0u);
			}
		}

		CHeightField field;
		ASSERT_EQ(field.Initialize(MakeTerrain([](double, double) { return 0.0; }, places)).error_or(""), "");

		SNodeCount const count{ CountNodes(least, most) };
		EXPECT_EQ(count.numTiles, places.size());
		EXPECT_EQ(count.numNodes, field.GetNodes().size()) << least.x << ", " << least.y << " to " << most.x << ", " << most.y;
		EXPECT_EQ(count.numHoled, static_cast<uint64_t>(std::ranges::count_if(field.GetNodes(), [](SNode const& node) { return !node.tile.holes.empty(); })))
			<< least.x << ", " << least.y << " to " << most.x << ", " << most.y;
		EXPECT_EQ(count.numLevels, field.GetNodes().back().tile.level + 1u);
	}

	EXPECT_EQ(CountNodes(Math::IVec2{ 2 }, Math::IVec2{ 2 }), SNodeCount{});
	EXPECT_EQ(CountNodes(Math::IVec2{ -1'000'000'000 }, Math::IVec2{ 1'000'000'000 }).numTiles, 4'000'000'000'000'000'000u);
}

//////////////////////////////////////////////////////////////////////////
TEST(HeightField, RefusesTilesThatMakeNoGround)
{
	EXPECT_NE(WhyRefused(STerrainData{}), "") << "None";
	EXPECT_NE(WhyRefused(MakeTerrain(GetRamp, std::array{ STilePlace{}, STilePlace{} })), "") << "One twice";
	EXPECT_NE(WhyRefused(MakeTerrain(GetRamp, std::array{ STilePlace{ { 0, 0 }, 0u }, STilePlace{ { 0, 0 }, 1u } })), "") << "One over another";
	EXPECT_NE(WhyRefused(MakeTerrain(GetRamp, std::array{ STilePlace{ { 0, 0 }, 0u }, STilePlace{ { 0, 0 }, 3u } })), "") << "One over another, three levels up";
	EXPECT_NE(WhyRefused(MakeTerrain(GetRamp, std::array{ STilePlace{ { 3, 0 }, 0u }, STilePlace{ { 1, 0 }, 2u } })), "") << "One beside another four times its size";
	EXPECT_NE(WhyRefused(MakeTerrain([](double, double) { return 0.0; }, std::array{ STilePlace{ { 1 << 17, 0 }, 0u } })), "") << "Too far out";

	STerrainData cut{ MakeTerrain(GetRamp, std::array{ STilePlace{} }) };
	cut.tiles.front().heights.pop_back();
	EXPECT_NE(WhyRefused(std::move(cut)), "") << "A sample short";

	for (auto const& [spacing, offset, step] : { std::tuple{ 1.0f, 0.0f, 0.0f }, std::tuple{ 0.0f, 0.0f, 0.01f }, std::tuple{ -1.0f, 0.0f, 0.01f }, std::tuple{ NAN, 0.0f, 0.01f },
	                                             std::tuple{ 1.0f, INFINITY, 0.01f }, std::tuple{ 1.0f, 0.0f, 1.0e36f }, std::tuple{ 1.0e38f, 0.0f, 0.01f }, std::tuple{ 1.0e-40f, 0.0f, 0.01f } })
	{
		STerrainData data{ MakeTerrain(GetRamp, std::array{ STilePlace{} }) };
		data.spacing      = spacing;
		data.heightOffset = offset;
		data.heightStep   = step;
		EXPECT_NE(WhyRefused(std::move(data)), "") << spacing << " m between samples, heights from " << offset << " in steps of " << step;
	}
}

// Of two tiles of one size, and of a tile and one of twice its size.
// Negative control: only samples of one level compared, which lets the second by.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, RefusesTilesThatDifferWhereTheyMeet)
{
	STerrainData const whole{ MakeTerrain(GetHills, GetTwoSizes()) };
	EXPECT_EQ(WhyRefused(STerrainData{ whole }), "");

	auto const refusesAfter = [&whole](uint32_t const x, uint32_t const z)
	{
		STerrainData changed{ whole };
		STile&       tile{ *std::ranges::find_if(changed.tiles, [](STile const& each) { return each.level == 0u && each.place == Math::IVec2{ 0 }; }) };
		++tile.heights[z * SamplesPerSide + x];

		return !WhyRefused(std::move(changed)).empty();
	};

	EXPECT_TRUE(refusesAfter(QuadsPerTile, 33u));
	EXPECT_TRUE(refusesAfter(0u, 34u));
	EXPECT_FALSE(refusesAfter(0u, 33u)) << "The coarser one has no sample there";
	EXPECT_FALSE(refusesAfter(50u, 33u));

	// Holes just inside the border make it one of the parent's, which then says nothing of the sample.
	STerrainData holed{ whole };
	STile&       tile{ *std::ranges::find_if(holed.tiles, [](STile const& each) { return each.level == 0u && each.place == Math::IVec2{ 1, 0 }; }) };

	for (uint32_t z{ 40u }; z < 44u; ++z)
	{
		CutHole(tile, 126u, z);
	}

	tile.heights[42u * SamplesPerSide + QuadsPerTile] += 500u;
	EXPECT_NE(WhyRefused(std::move(holed)), "");
}

// Negative control: a tile's edges compared with those beside it alone.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, RefusesTilesThatDifferWhereTheirCornersMeet)
{
	STerrainData data{ MakeTerrain(GetHills, std::array{ STilePlace{ { 0, 0 } }, STilePlace{ { 1, 1 } } }) };
	EXPECT_EQ(WhyRefused(STerrainData{ data }), "");

	++data.tiles.front().heights.back();
	EXPECT_NE(WhyRefused(std::move(data)), "");
}

// Beside a node on each side: its own parent, another, or none beyond the terrain's end.
//////////////////////////////////////////////////////////////////////////
TEST(HeightField, KnowsTheCoarserNodeBeyondEachSide)
{
	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain(GetRamp, GetTwoSizes())).has_value());

	constexpr std::array Beyond{ Math::IVec2{ -1, 0 }, Math::IVec2{ 1, 0 }, Math::IVec2{ 0, -1 }, Math::IVec2{ 0, 1 } };
	uint32_t             numNone{ 0u };

	for (uint32_t index{ 0u }; index < field.GetFirstRoot(); ++index)
	{
		SNode const& node{ field.GetNode(index) };

		for (uint32_t side{ 0u }; side < NumSides; ++side)
		{
			Math::IVec2 const place{ node.tile.place + Beyond[side] };
			SNode const* const pBeside{ FindNode(field, Math::IVec2{ place.x >> 1, place.y >> 1 }, node.tile.level + 1u) };
			uint32_t const     beside{ field.GetCoarserBeside(index, static_cast<ESide>(side)) };

			ASSERT_EQ(beside == InvalidIndex, pBeside == nullptr);
			ASSERT_TRUE(pBeside == nullptr || pBeside == &field.GetNode(beside));
			numNone += (pBeside == nullptr) ? 1u : 0u;
		}
	}

	EXPECT_GT(numNone, 0u);

	for (uint32_t root{ field.GetFirstRoot() }; root < field.GetNodes().size(); ++root)
	{
		EXPECT_EQ(field.GetNode(root).parent, InvalidIndex);
		EXPECT_EQ(field.GetCoarserBeside(root, ESide::MostX), InvalidIndex);
	}
}
} // namespace Tge::Terrain
