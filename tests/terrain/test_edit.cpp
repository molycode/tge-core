#include "ground.hpp"

#include <tge/init/init.hpp>
#include <tge/terrain/grid.hpp>
#include <tge/terrain/height_field.hpp>
#include <tge/terrain/kinds.hpp>
#include <tge/terrain/level_gaps.hpp>
#include <tge/terrain/node.hpp>
#include <tge/terrain/node_list.hpp>
#include <tge/terrain/terrain_data.hpp>
#include <tge/threading/job_group.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace Tge::Terrain
{
namespace
{
//////////////////////////////////////////////////////////////////////////
bool IsTheSame(SNode const& one, SNode const& other)
{
	auto const isSameNormal = [](SPackedNormal const& a, SPackedNormal const& b) { return a.x == b.x && a.z == b.z; };
	auto const isSamePatch  = [](SPatch const& a, SPatch const& b)
	{
		return a.lowest == b.lowest && a.highest == b.highest && a.hasHoles == b.hasHoles && a.isEmpty == b.isEmpty && a.kinds == b.kinds;
	};

	bool const hasSameGaps{ (one.pGaps == nullptr || other.pGaps == nullptr) ? one.pGaps == other.pGaps : *one.pGaps == *other.pGaps };

	return hasSameGaps && one.tile == other.tile && std::ranges::equal(one.normals, other.normals, isSameNormal) && std::ranges::equal(one.patches, other.patches, isSamePatch)
	    && one.children == other.children && one.parent == other.parent && one.lowest == other.lowest && one.highest == other.highest && one.error == other.error
	    && one.coarserSides == other.coarserSides && one.givenEdges == other.givenEdges && one.isLeaf == other.isLeaf;
}

//////////////////////////////////////////////////////////////////////////
uint32_t CountDifferent(CHeightField const& one, CHeightField const& other)
{
	uint32_t numDifferent{ static_cast<uint32_t>(one.GetNodes().size() != other.GetNodes().size()) };

	for (uint32_t i{ 0u }; numDifferent == 0u && i < one.GetNodes().size(); ++i)
	{
		numDifferent += IsTheSame(one.GetNode(i), other.GetNode(i)) ? 0u : 1u;
	}

	return numDifferent;
}

// A round place that is lifted, painted or cut out, over whatever tiles it reaches: in steps of the terrain from its origin.
struct SDab final
{
	Math::IVec2 centre{ 0 };
	int32_t     radius{ 0 };
	int32_t     lift{ 0 };
	uint32_t    kind{ 0u };
	bool        cuts{ false };
};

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

//////////////////////////////////////////////////////////////////////////
std::shared_ptr<CHeightField const> MakeField(STerrainData data)
{
	auto       field{ std::make_shared<CHeightField>() };
	auto const result{ field->Initialize(std::move(data)) };
	EXPECT_TRUE(result.has_value()) << result.error();

	return field;
}

//////////////////////////////////////////////////////////////////////////
std::string WhyRefused(CHeightField const& field, std::vector<STile>&& tiles)
{
	auto const edited{ field.Edit(std::move(tiles)) };

	return edited.has_value() ? std::string{} : edited.error();
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// Bit for bit, over tiles of two sizes and across their borders, one edit upon the other.
// Negative control: FindNormals by the straightened heights.
TEST(TerrainEdit, AnEditedFieldIsTheOneMadeAnewOfTheSameTiles)
{
	constexpr uint32_t NumEdits{ 30u };

	STerrainData                        data{ MakeTerrain(GetHills, GetTwoSizes()) };
	std::shared_ptr<CHeightField const> field{ MakeField(data) };
	std::mt19937                        random{ 3u };
	std::uniform_int_distribution       along{ -260, 516 };
	std::uniform_int_distribution       radius{ 1, 70 };
	std::uniform_int_distribution       lift{ -900, 900 };

	for (uint32_t i{ 0u }; i < NumEdits; ++i)
	{
		SDab const dab{ .centre = Math::IVec2{ along(random), along(random) },
			            .radius = radius(random),
			            .lift   = lift(random),
			            .kind   = (i % 3u == 1u) ? i % 7u : 0u,
			            .cuts   = i % 5u == 4u };

		auto edited{ field->Edit(Apply(data, dab)) };
		ASSERT_TRUE(edited.has_value()) << "edit " << i << ": " << edited.error();
		field = std::move(*edited);

		std::shared_ptr<CHeightField const> const anew{ MakeField(data) };
		ASSERT_EQ(CountDifferent(*field, *anew), 0u) << "edit " << i << " at " << dab.centre.x << ", " << dab.centre.y << ", " << dab.radius << " wide";
		ASSERT_EQ(field->GetBounds().min, anew->GetBounds().min);
		ASSERT_EQ(field->GetBounds().max, anew->GetBounds().max);
	}
}

//////////////////////////////////////////////////////////////////////////
// Only the row next to the edge changes, so that the tile beyond it is not among the edited ones, and its normals along the edge do all the same.
// Negative control: FindLeaning without the nodes beside.
TEST(TerrainEdit, ANeighboursEdgeLeansByWhatChangesBesideIt)
{
	STerrainData                              data{ MakeTerrain(GetHills, GetTwoSizes()) };
	std::shared_ptr<CHeightField const> const before{ MakeField(data) };
	std::vector<STile>                        tiles{ Apply(data, SDab{ .centre = Math::IVec2{ 126, 40 }, .radius = 1, .lift = 500 }) };
	ASSERT_EQ(tiles.size(), 1u);

	auto const after{ before->Edit(std::move(tiles)) };
	ASSERT_TRUE(after.has_value()) << after.error();
	EXPECT_EQ(CountDifferent(**after, *MakeField(data)), 0u);
}

//////////////////////////////////////////////////////////////////////////
// Where the finer tile has a hole at the edge the coarser one alone says how high it is there, and may change alone.
// Negative controls: Replace without what it straightens anew, and without the heights of those.
TEST(TerrainEdit, BesideAHoleAFinerEdgeFollowsTheCoarserTile)
{
	STerrainData data{ MakeTerrain(GetHills, GetTwoSizes()) };

	// The two quads round one sample of the edge: those beside it have ground, and lie between it and the next.
	auto const finer{ std::ranges::find_if(data.tiles, [](STile const& tile) { return tile.level == 0u && tile.place == Math::IVec2{ 0, 0 }; }) };
	ASSERT_NE(finer, data.tiles.end());
	finer->holes.assign(HoleWordsPerTile, 0u);
	finer->holes[63u * HoleWordsPerRow] = 1u;
	finer->holes[64u * HoleWordsPerRow] = 1u;

	auto const coarser{ std::ranges::find_if(data.tiles, [](STile const& tile) { return tile.level == 1u && tile.place == Math::IVec2{ -1, 0 }; }) };
	ASSERT_NE(coarser, data.tiles.end());
	ASSERT_TRUE(coarser->holes.empty());

	std::shared_ptr<CHeightField const> const before{ MakeField(data) };
	coarser->heights[32u * SamplesPerSide + QuadsPerTile] += 9'000u;  // over all of the ground beside it

	auto const after{ before->Edit({ *coarser }) };
	ASSERT_TRUE(after.has_value()) << after.error();
	EXPECT_EQ(CountDifferent(**after, *MakeField(data)), 0u);
}

//////////////////////////////////////////////////////////////////////////
// What an undo step weighs, and what an edit costs: a dab within a tile takes that one and those over it.
// Negative control: HasOtherSlopeBeside always true.
TEST(TerrainEdit, ItSharesEveryNodeThatStaysAsItIs)
{
	STerrainData                              data{ MakeTerrain(GetHills, GetTwoSizes()) };
	std::shared_ptr<CHeightField const> const before{ MakeField(data) };
	auto const                                after{ before->Edit(Apply(data, SDab{ .centre = Math::IVec2{ 50, 70 }, .radius = 20, .lift = 300 })) };
	ASSERT_TRUE(after.has_value());

	for (uint32_t i{ 0u }; i < before->GetNodes().size(); ++i)
	{
		STile const& tile{ before->GetNode(i).tile };
		bool const   isUnder{ (Math::IVec2{ 50, 70 } >> static_cast<int32_t>(tile.level)) / static_cast<int32_t>(QuadsPerTile) == tile.place };

		EXPECT_EQ(before->SharesNode(**after, i), !isUnder) << tile.place.x << ", " << tile.place.y << " of level " << tile.level;
	}
}

//////////////////////////////////////////////////////////////////////////
// Of more nodes than a chunk of the list has. The field before stays as it was, though the two have most chunks in common.
// Negative controls: CNodeList::Replace without a chunk of its own; FindUnshared that takes the last node of a chunk for all of it.
TEST(TerrainEdit, WhatTwoFieldsDoNotShareIsFoundAndTheOneBeforeStays)
{
	std::vector<STilePlace> places;

	for (int32_t i{ 0 }; i < 400; ++i)
	{
		places.emplace_back(Math::IVec2{ i % 20 - 10, i / 20 - 10 }, 0u);
	}

	STerrainData                              data{ MakeTerrain(GetHills, places) };
	STerrainData const                        old{ data };
	std::shared_ptr<CHeightField const> const before{ MakeField(data) };
	auto const                                after{ before->Edit(Apply(data, SDab{ .centre = Math::IVec2{ 300, -200 }, .radius = 90, .lift = 700 })) };
	ASSERT_TRUE(after.has_value()) << after.error();
	ASSERT_GT(before->GetNodes().size(), 2u * CNodeList::NodesPerChunk);

	std::vector<uint32_t> unshared;

	for (uint32_t i{ 0u }; i < before->GetNodes().size(); ++i)
	{
		if (!before->SharesNode(**after, i))
		{
			unshared.emplace_back(i);
		}
	}

	EXPECT_FALSE(unshared.empty());
	EXPECT_LT(unshared.size(), 30u);
	EXPECT_EQ((*after)->FindUnshared(*before), unshared);
	EXPECT_TRUE(before->FindUnshared(*before).empty());
	EXPECT_EQ(CountDifferent(*before, *MakeField(old)), 0u);
	EXPECT_EQ(CountDifferent(**after, *MakeField(data)), 0u);
}

//////////////////////////////////////////////////////////////////////////
TEST(TerrainEdit, TheTilesAreTheSameWhateverTheirHeightsAre)
{
	std::shared_ptr<CHeightField const> const field{ MakeField(MakeTerrain(GetHills, GetTwoSizes())) };

	STerrainData fewer{ MakeTerrain(GetHills, GetTwoSizes()) };
	fewer.tiles.pop_back();

	STerrainData finer{ MakeTerrain(GetHills, GetTwoSizes()) };
	finer.heightStep *= 0.5f;

	STerrainData elsewhere{ MakeTerrain(GetHills, GetTwoSizes()) };

	for (STile& tile : elsewhere.tiles)
	{
		tile.place += 8 >> tile.level;
	}

	EXPECT_TRUE(field->HasSameTiles(*MakeField(MakeTerrain(GetRamp, GetTwoSizes()))));
	EXPECT_FALSE(field->HasSameTiles(*MakeField(std::move(fewer))));
	EXPECT_FALSE(field->HasSameTiles(*MakeField(std::move(finer))));
	EXPECT_FALSE(field->HasSameTiles(*MakeField(std::move(elsewhere))));
}

//////////////////////////////////////////////////////////////////////////
// Half of it of tiles twice the size, and each level but the last of far more nodes than a thread takes at once.
// Negative controls: ForEach in place of each ForEachByLevel, which hands out all levels at once.
TEST(TerrainEdit, ManyThreadsMakeTheGroundThatOneMakes)
{
	std::vector<STilePlace> places;

	for (int32_t i{ 0 }; i < 16 * 8; ++i)
	{
		places.emplace_back(Math::IVec2{ i % 8, i / 8 - 8 }, 0u);
	}

	for (int32_t i{ 0 }; i < 8 * 4; ++i)
	{
		places.emplace_back(Math::IVec2{ i % 4 - 4, i / 4 - 4 }, 1u);
	}

	STerrainData data{ MakeTerrain(GetHills, places) };
	Apply(data, SDab{ .centre = Math::IVec2{ 100, 90 }, .radius = 240, .cuts = true });

	STerrainData             after{ data };
	std::vector<STile> const changed{ Apply(after, SDab{ .centre = Math::IVec2{ 5, 250 }, .radius = 700, .lift = 400, .kind = 3u }) };
	ASSERT_GT(changed.size(), 64u);

	std::shared_ptr<CHeightField const> const byOne{ MakeField(data) };
	auto const                                editedByOne{ byOne->Edit(std::vector<STile>{ changed }) };
	ASSERT_TRUE(editedByOne.has_value()) << editedByOne.error();

	Tge::Initialize();

	{
		std::shared_ptr<CHeightField const> const byMany{ MakeField(data) };
		auto const                                editedByMany{ byMany->Edit(std::vector<STile>{ changed }) };

		EXPECT_EQ(CountDifferent(*byMany, *byOne), 0u);
		EXPECT_TRUE(editedByMany.has_value() && CountDifferent(**editedByMany, **editedByOne) == 0u);
	}

	Tge::Terminate();
}

//////////////////////////////////////////////////////////////////////////
// Whose passes leave out what no thread has begun, but for one of so few nodes that it goes to none.
// Negative controls: ForEach that says it is whole; AddParents that does not ask.
TEST(TerrainEdit, NoGroundIsMadeInAJobThatWasCalledOff)
{
	std::vector<STilePlace> places;

	for (int32_t i{ 0 }; i < 8 * 8; ++i)
	{
		places.emplace_back(Math::IVec2{ i % 8, i / 8 }, 0u);
	}

	Tge::Initialize();

	for (std::vector<STilePlace> const& ground : { places, std::vector<STilePlace>{ { Math::IVec2{ 0, 0 }, 0u }, { Math::IVec2{ 1, 0 }, 1u } } })
	{
		STerrainData                              data{ MakeTerrain(GetHills, ground) };
		std::shared_ptr<CHeightField const> const before{ MakeField(data) };
		std::vector<STile>                        changed{ Apply(data, SDab{ .centre = Math::IVec2{ 500, 500 }, .radius = 800, .lift = 400 }) };
		CHeightField                              field;
		bool                                      isMade{ true };
		bool                                      isEdited{ true };

		Threading::CJobGroup jobs;
		jobs.SubmitJob([&]
		{
			jobs.Cancel();
			isMade   = field.Initialize(std::move(data)).has_value();
			isEdited = before->Edit(std::move(changed)).has_value();
		});
		jobs.Wait();

		EXPECT_FALSE(isMade);
		EXPECT_TRUE(field.GetNodes().empty());
		EXPECT_FALSE(isEdited);
	}

	Tge::Terminate();
}

//////////////////////////////////////////////////////////////////////////
// Negative control: GetTile without the given edges.
TEST(TerrainEdit, ItsDataMakesTheSameGround)
{
	STerrainData data{ MakeTerrain(GetHills, GetTwoSizes()) };
	data.tiles.front().painted.assign(PaintedWordsPerTile, 0x00FF00FFu);

	std::shared_ptr<CHeightField const> const field{ MakeField(data) };
	STerrainData                              kept{ field->GetData() };

	ASSERT_EQ(kept.tiles.size(), data.tiles.size());

	for (STile const& tile : data.tiles)
	{
		EXPECT_TRUE(std::ranges::contains(kept.tiles, tile)) << tile.place.x << ", " << tile.place.y << " of level " << tile.level;
	}

	EXPECT_EQ(CountDifferent(*field, *MakeField(std::move(kept))), 0u);
}

//////////////////////////////////////////////////////////////////////////
// Negative controls: Replace without its CheckEdges; and without regard to isLeaf.
TEST(TerrainEdit, RefusesTilesThatDoNotFit)
{
	STerrainData const                        data{ MakeTerrain(GetHills, GetTwoSizes()) };
	std::shared_ptr<CHeightField const> const field{ MakeField(data) };

	STile lifted{ data.tiles.front() };
	std::ranges::for_each(lifted.heights, [](uint16_t& height) { ++height; });
	EXPECT_TRUE(WhyRefused(*field, { lifted }).contains("differ where they meet"));

	STile elsewhere{ data.tiles.front() };
	elsewhere.place.x += 100;
	EXPECT_FALSE(WhyRefused(*field, { elsewhere }).empty());

	STile coarser{ field->GetNode(field->GetNodes().size() - 1u).tile };
	EXPECT_FALSE(WhyRefused(*field, { coarser }).empty());

	STile half{ data.tiles.front() };
	half.heights.resize(100u);
	EXPECT_FALSE(WhyRefused(*field, { half }).empty());

	STile halfPainted{ data.tiles.front() };
	halfPainted.painted.resize(3u);
	EXPECT_FALSE(WhyRefused(*field, { halfPainted }).empty());

	EXPECT_FALSE(WhyRefused(*field, { data.tiles.front(), data.tiles.front() }).empty());
	EXPECT_EQ(WhyRefused(*field, { data.tiles.front() }), "");
}
} // namespace Tge::Terrain
