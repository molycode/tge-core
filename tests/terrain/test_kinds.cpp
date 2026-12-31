#include "ground.hpp"

#include <tge/terrain/grid.hpp>
#include <tge/terrain/height_field.hpp>
#include <tge/terrain/kinds.hpp>
#include <tge/terrain/node.hpp>
#include <tge/terrain/painted.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace Tge::Terrain
{
namespace
{
//////////////////////////////////////////////////////////////////////////
// By a sample's place in steps from the origin, so that tiles agree where they meet.
void SetKinds(STerrainData& data, auto const& kindsAt)
{
	for (STile& tile : data.tiles)
	{
		tile.kinds.resize(SamplesPerTile);

		for (uint32_t i{ 0u }; i < SamplesPerTile; ++i)
		{
			Math::IVec2 const within{ static_cast<int32_t>(i % SamplesPerSide), static_cast<int32_t>(i / SamplesPerSide) };

			tile.kinds[i] = PackKinds(kindsAt((tile.place * static_cast<int32_t>(QuadsPerTile) + within) * static_cast<int32_t>(1u << tile.level)));
		}
	}
}

//////////////////////////////////////////////////////////////////////////
uint32_t CountKinds(STile const& tile, uint32_t const x, uint32_t const z)
{
	std::set<uint32_t> kinds;

	for (uint32_t corner{ 0u }; corner < 4u; ++corner)
	{
		SKinds const own{ UnpackKinds(tile.kinds[(z + corner / 2u) * SamplesPerSide + x + corner % 2u]) };

		kinds.insert(own.first);
		kinds.insert(own.second);
	}

	return static_cast<uint32_t>(kinds.size());
}

//////////////////////////////////////////////////////////////////////////
uint32_t CountQuadsOfMore(std::vector<STile> const& tiles, uint32_t const most)
{
	uint32_t numQuads{ 0u };

	for (STile const& tile : tiles)
	{
		for (uint32_t quad{ 0u }; quad < QuadsPerTile * QuadsPerTile; ++quad)
		{
			numQuads += (CountKinds(tile, quad % QuadsPerTile, quad / QuadsPerTile) > most) ? 1u : 0u;
		}
	}

	return numQuads;
}

//////////////////////////////////////////////////////////////////////////
// Any kind anywhere, but the same in any order of asking.
SKinds GetNoise(Math::IVec2 const& steps)
{
	std::minstd_rand random{ static_cast<uint32_t>(steps.x * 73856093 ^ steps.y * 19349663) };
	random.discard(3u);

	return SKinds{ .first = static_cast<uint32_t>(random() / 7u % MaxKinds), .second = static_cast<uint32_t>(random() / 7u % MaxKinds),
		           .share = static_cast<uint32_t>(random() / 7u % (WholeShare + 1u)) };
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// Negative control: PackKinds keeping a second kind of no share.
TEST(Kinds, ASampleOfOneKindHasOneForm)
{
	EXPECT_EQ(UnpackKinds(PackKinds(SKinds{ .first = 31u, .second = 7u, .share = 62u })), (SKinds{ .first = 31u, .second = 7u, .share = 62u }));

	uint16_t const one{ PackKinds(SKinds{ .first = 9u, .second = 9u }) };
	EXPECT_EQ(PackKinds(SKinds{ .first = 9u, .second = 4u, .share = 0u }), one);
	EXPECT_EQ(PackKinds(SKinds{ .first = 4u, .second = 9u, .share = WholeShare }), one);
	EXPECT_EQ(PackKinds(SKinds{ .first = 9u, .second = 9u, .share = 30u }), one);
	EXPECT_EQ(PackKinds(SKinds{}), 0u);
}

//////////////////////////////////////////////////////////////////////////
// Noise, whose every quad has some seven, over tiles of two sizes.
// Negative control: `set` in LimitKinds changing the sample of its own tile alone.
TEST(Kinds, NoQuadKeepsMoreThanThreeAndTilesStillAgree)
{
	STerrainData data{ MakeTerrain(GetHills, GetTwoSizes()) };
	SetKinds(data, GetNoise);
	ASSERT_GT(CountQuadsOfMore(data.tiles, MaxKindsPerQuad), 100'000u);

	LimitKinds(data.tiles);
	EXPECT_EQ(CountQuadsOfMore(data.tiles, MaxKindsPerQuad), 0u);

	CHeightField field;
	auto const   ground{ field.Initialize(std::move(data)) };
	EXPECT_TRUE(ground.has_value()) << ground.error();
}

//////////////////////////////////////////////////////////////////////////
// Three painted corners of a kind each, amid ground that is all of a fourth: it is the one that most of the ground is, and goes at the fourth corner all the same.
// Negative controls: LimitKinds without MakeRoomForPaint; without its look for tiles that named none.
TEST(Kinds, AmidPaintTheCommonestKindGivesWay)
{
	STerrainData data{ MakeTerrain(GetHills, GetTwoSizes()) };
	STile&       tile{ data.tiles.front() };

	uint32_t const                first{ 60u * SamplesPerSide + 60u };
	std::array<uint32_t, 3> const painted{ first, first + 1u, first + SamplesPerSide };

	tile.kinds.assign(SamplesPerTile, 0u);

	for (uint32_t i{ 0u }; i < painted.size(); ++i)
	{
		tile.kinds[painted[i]] = PackKinds(SKinds{ .first = i + 1u, .second = i + 1u });
		SetPainted(tile, painted[i], true);
	}

	LimitKinds(data.tiles);

	for (uint32_t i{ 0u }; i < painted.size(); ++i)
	{
		EXPECT_EQ(UnpackKinds(data.tiles.front().kinds[painted[i]]).first, i + 1u);
	}

	EXPECT_LE(CountKinds(data.tiles.front(), 60u, 60u), MaxKindsPerQuad);
	EXPECT_TRUE(data.tiles.back().kinds.empty());
}

//////////////////////////////////////////////////////////////////////////
// A painted ring of three kinds by its sectors, over the border of tiles of two sizes and amid noise.
// Negative control: MakeRoomForPaint that lets painted corners give way too.
TEST(Kinds, WhatIsPaintedStaysAndItsNeighboursGiveWay)
{
	STerrainData data{ MakeTerrain(GetHills, GetTwoSizes()) };

	auto const isOnRing = [](Math::IVec2 const& steps)
	{
		float const away{ Math::Length(Math::Vec2{ steps } - Math::Vec2{ 128.0f, 60.0f }) };

		return away > 20.0f && away < 45.0f;
	};

	SetKinds(data, [&isOnRing](Math::IVec2 const& steps)
	{
		return isOnRing(steps) ? SKinds{ .first = 5u + ((steps.x > 128) ? 1u : 0u) + ((steps.y > 60) ? 1u : 0u), .second = 9u, .share = (steps.x + steps.y) % 3 == 0 ? 20u : 0u } : GetNoise(steps);
	});

	uint32_t numPainted{ 0u };

	for (STile& tile : data.tiles)
	{
		for (uint32_t i{ 0u }; i < SamplesPerTile; ++i)
		{
			Math::IVec2 const within{ static_cast<int32_t>(i % SamplesPerSide), static_cast<int32_t>(i / SamplesPerSide) };
			bool const        isPainted{ isOnRing((tile.place * static_cast<int32_t>(QuadsPerTile) + within) * static_cast<int32_t>(1u << tile.level)) };

			SetPainted(tile, i, isPainted);
			numPainted += isPainted ? 1u : 0u;
		}
	}

	std::vector<STile> const before{ data.tiles };
	LimitKinds(data.tiles);
	EXPECT_EQ(CountQuadsOfMore(data.tiles, MaxKindsPerQuad), 0u);

	uint32_t numChanged{ 0u };

	for (uint32_t tile{ 0u }; tile < before.size(); ++tile)
	{
		for (uint32_t i{ 0u }; i < SamplesPerTile; ++i)
		{
			numChanged += (IsPainted(before[tile], i) && data.tiles[tile].kinds[i] != before[tile].kinds[i]) ? 1u : 0u;
		}
	}

	EXPECT_GT(numPainted, 3'000u);
	EXPECT_EQ(numChanged, 0u);
}

//////////////////////////////////////////////////////////////////////////
// Four fields that meet in a point, and one kind along their border: all is well but at that point.
// Negative control: LimitKinds taking every quad of more than two for one too many.
TEST(Kinds, WhatIsWithinTheLimitIsLeftAlone)
{
	STerrainData data{ MakeTerrain(GetRamp, GetTwoSizes()) };

	SetKinds(data, [](Math::IVec2 const& steps)
	{
		return SKinds{ .first = 1u + (steps.x > 40 ? 1u : 0u) + (steps.y > 50 ? 2u : 0u), .second = 0u, .share = (steps.x == 40) ? 20u : 0u };
	});

	std::vector<STile> const before{ data.tiles };
	uint32_t const           numTooMany{ CountQuadsOfMore(before, MaxKindsPerQuad) };
	ASSERT_EQ(numTooMany, 1u);
	LimitKinds(data.tiles);

	uint32_t numChanged{ 0u };

	for (uint32_t tile{ 0u }; tile < before.size(); ++tile)
	{
		for (uint32_t sample{ 0u }; sample < SamplesPerTile; ++sample)
		{
			numChanged += (data.tiles[tile].kinds[sample] != before[tile].kinds[sample]) ? 1u : 0u;
		}
	}

	EXPECT_GT(numChanged, 0u);
	EXPECT_LE(numChanged, 4u);
	EXPECT_EQ(CountQuadsOfMore(data.tiles, MaxKindsPerQuad), 0u);
}

//////////////////////////////////////////////////////////////////////////
// Tools leave what they like under a hole. One of two tiles is a hole along their border, with noise under it, and the other has two kinds there.
// Negative control: LimitKinds going over a hole's quads.
TEST(Kinds, WhatLiesUnderAHoleChangesNothing)
{
	constexpr std::array Places{ STilePlace{ .place = Math::IVec2{ 0, 0 } }, STilePlace{ .place = Math::IVec2{ 1, 0 } } };

	STerrainData data{ MakeTerrain(GetRamp, Places) };

	SetKinds(data, [](Math::IVec2 const& steps)
	{
		return (steps.x <= static_cast<int32_t>(QuadsPerTile)) ? GetNoise(steps) : SKinds{ .first = 1u, .second = 2u, .share = 30u };
	});

	STile& holed{ data.tiles[0] };
	STile& beside{ data.tiles[1] };
	holed.holes.assign(HoleWordsPerTile, ~0u);
	holed.holes[0] &= ~1u;

	for (uint32_t z{ 0u }; z < SamplesPerSide; ++z)
	{
		beside.kinds[z * SamplesPerSide] = PackKinds(SKinds{ .first = 1u, .second = 3u, .share = 30u });
	}

	// Of three kinds each, which is within the limit; and the one quad of the other that is there.
	std::vector<uint16_t> const kindsBeside{ beside.kinds };
	uint16_t const              underTheHole{ holed.kinds[50u * SamplesPerSide + 50u] };
	LimitKinds(data.tiles);

	EXPECT_EQ(data.tiles[1].kinds, kindsBeside);
	EXPECT_EQ(data.tiles[0].kinds[50u * SamplesPerSide + 50u], underTheHole);
	EXPECT_LE(CountKinds(data.tiles[0], 0u, 0u), MaxKindsPerQuad);
}

//////////////////////////////////////////////////////////////////////////
// Four kinds meet in one quad, as much of each, and nearly all of the ground is a tile beside it of kind 0 that names none.
// Negative control: FindRanks passing over a tile without kinds.
TEST(Kinds, ATileThatNamesNoneCountsAsKind0)
{
	constexpr std::array Places{ STilePlace{ .place = Math::IVec2{ 0, 0 } }, STilePlace{ .place = Math::IVec2{ 2, 0 } } };

	STerrainData data{ MakeTerrain(GetRamp, Places) };
	STile&       tile{ data.tiles[0] };
	tile.kinds.assign(SamplesPerTile, PackKinds(SKinds{ .first = 1u }));

	uint32_t const                first{ 60u * SamplesPerSide + 60u };
	std::array<uint32_t, 4> const corners{ first, first + 1u, first + SamplesPerSide, first + SamplesPerSide + 1u };

	for (uint32_t kind{ 0u }; kind < corners.size(); ++kind)
	{
		tile.kinds[corners[kind]] = PackKinds(SKinds{ .first = kind });
	}

	LimitKinds(data.tiles);

	EXPECT_EQ(UnpackKinds(tile.kinds[corners[0]]).first, 0u);
	EXPECT_EQ(UnpackKinds(tile.kinds[corners[1]]).first, 0u) << "the first of the three that there is as little of";
}

//////////////////////////////////////////////////////////////////////////
// Negative control: FillHoles carrying the heights alone.
TEST(Kinds, UnderAHoleTheyGoOnAsAtItsRim)
{
	STerrainData data{ MakeTerrain(GetRamp, GetTwoSizes()) };
	SetKinds(data, [](Math::IVec2 const&) { return SKinds{ .first = 5u }; });

	auto const holed{ std::ranges::find_if(data.tiles, [](STile const& tile) { return tile.level == 0u; }) };
	holed->holes.resize(HoleWordsPerTile);

	for (uint32_t z{ 40u }; z < 60u; ++z)
	{
		holed->holes[z * HoleWordsPerRow + 1u] = 0x000fffffu;

		for (uint32_t x{ 33u }; x < 52u && z > 40u; ++x)
		{
			holed->kinds[z * SamplesPerSide + x] = 0u;
		}
	}

	CHeightField field;
	ASSERT_TRUE(field.Initialize(std::move(data)).has_value());

	uint32_t numOthers{ 0u };

	for (SNode const& node : field.GetNodes())
	{
		numOthers += static_cast<uint32_t>(std::ranges::count_if(node.tile.kinds, [](uint16_t const kinds) { return UnpackKinds(kinds).first != 5u; }));
	}

	EXPECT_EQ(numOthers, 0u);
}

//////////////////////////////////////////////////////////////////////////
// A tile of kind 0 alone beside one that names its kinds, too.
// Negative control: FillParent taking the kinds of the sample beside.
TEST(Kinds, ACoarserLevelHasThoseOfItsSamples)
{
	STerrainData data{ MakeTerrain(GetRamp, GetTwoSizes()) };

	auto const kindsAt = [](Math::IVec2 const& steps)
	{
		return (steps.x > 0 && steps.x < 100 && steps.y > 0 && steps.y < 100) ? GetNoise(steps) : SKinds{};
	};

	SetKinds(data, kindsAt);

	for (STile& tile : data.tiles)
	{
		if (std::ranges::all_of(tile.kinds, [](uint16_t const kinds) { return kinds == 0u; }))
		{
			tile.kinds.clear();
		}
	}

	CHeightField field;
	ASSERT_TRUE(field.Initialize(std::move(data)).has_value());

	uint32_t numNodes{ 0u };

	for (SNode const& node : field.GetNodes())
	{
		for (uint32_t i{ 0u }; i < node.tile.kinds.size() && !node.isLeaf; ++i)
		{
			Math::IVec2 const within{ static_cast<int32_t>(i % SamplesPerSide), static_cast<int32_t>(i / SamplesPerSide) };
			Math::IVec2 const steps{ (node.tile.place * static_cast<int32_t>(QuadsPerTile) + within) * static_cast<int32_t>(1u << node.tile.level) };

			ASSERT_EQ(node.tile.kinds[i], PackKinds(kindsAt(steps))) << "level " << node.tile.level << ", sample " << i;
		}

		numNodes += (!node.isLeaf && !node.tile.kinds.empty()) ? 1u : 0u;
	}

	EXPECT_EQ(numNodes, field.GetNumLevels() - 1u);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: CheckEdges comparing the heights alone.
TEST(Kinds, RefusesTilesThatDifferInThem)
{
	auto const refusal = [](auto const& change)
	{
		STerrainData data{ MakeTerrain(GetRamp, GetTwoSizes()) };
		SetKinds(data, [](Math::IVec2 const&) { return SKinds{ .first = 3u }; });
		change(data.tiles.front());
		CHeightField field;
		auto const   result{ field.Initialize(std::move(data)) };

		return result.has_value() ? std::string{} : result.error();
	};

	EXPECT_EQ(refusal([](STile&) {}), "");
	EXPECT_TRUE(refusal([](STile& tile) { tile.kinds.back() = 0u; }).contains("differ where they meet"));
	EXPECT_TRUE(refusal([](STile& tile) { tile.kinds.clear(); }).contains("differ where they meet"));
	EXPECT_TRUE(refusal([](STile& tile) { tile.kinds.pop_back(); }).contains("has not the samples"));
}

//////////////////////////////////////////////////////////////////////////
// A kind on one odd sample is on no coarser level's, and yet under its patch.
// Negative controls: FindHeights without the children's kinds; FindKinds without the second kind.
TEST(TerrainKinds, APatchKnowsTheKindsOfAllTheGroundUnderIt)
{
	STerrainData data{ MakeTerrain(GetRamp, GetTwoSizes()) };

	auto const tile{ std::ranges::find_if(data.tiles, [](STile const& of) { return of.level == 0u && of.place == Math::IVec2{ 0 }; }) };
	ASSERT_NE(tile, data.tiles.end());
	tile->kinds.assign(SamplesPerTile, PackKinds(SKinds{ .first = 2u, .second = 2u, .share = 0u }));
	tile->kinds[size_t{ 37u } * SamplesPerSide + 71u] = PackKinds(SKinds{ .first = 2u, .second = 9u, .share = 20u });

	// Samples that tiles share are of the same kinds.
	for (STile& other : data.tiles)
	{
		other.kinds.resize(SamplesPerTile, PackKinds(SKinds{ .first = 2u, .second = 2u, .share = 0u }));
	}

	CHeightField field;
	auto const   result{ field.Initialize(std::move(data)) };
	ASSERT_TRUE(result.has_value()) << result.error();

	uint32_t numWith{ 0u };

	for (SNode const& node : field.GetNodes())
	{
		for (uint32_t patch{ 0u }; patch < PatchesPerTile; ++patch)
		{
			int32_t const     size{ static_cast<int32_t>(QuadsPerPatch << node.tile.level) };
			Math::IVec2 const first{ node.tile.place * static_cast<int32_t>(QuadsPerTile << node.tile.level)
				                     + Math::IVec2{ static_cast<int32_t>(patch % PatchesPerSide), static_cast<int32_t>(patch / PatchesPerSide) } * size };
			bool const        isOver{ first.x <= 71 && 71 < first.x + size && first.y <= 37 && 37 < first.y + size };

			EXPECT_EQ(node.patches[patch].kinds, (1u << 2u) | (isOver ? (1u << 9u) : 0u)) << "patch " << patch << " of level " << node.tile.level;
			numWith += isOver ? 1u : 0u;
		}
	}

	EXPECT_EQ(numWith, field.GetNumLevels());
}
} // namespace Tge::Terrain
