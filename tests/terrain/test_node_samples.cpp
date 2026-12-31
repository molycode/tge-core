#include "dab.hpp"
#include "field_source.hpp"
#include "ground.hpp"
#include "same_ground.hpp"

#include <tge/index.hpp>
#include <tge/terrain/height_field.hpp>
#include <tge/terrain/level_gaps.hpp>
#include <tge/terrain/node.hpp>
#include <tge/terrain/node_samples.hpp>
#include <tge/terrain/terrain_data.hpp>
#include <tge/terrain/terrain_index.hpp>
#include <tge/terrain/terrain_stream.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace Tge::Terrain
{
namespace
{
//////////////////////////////////////////////////////////////////////////
// Tiles of two sizes with kinds and holes across their borders, some of it by an edit: a node's edges then were straightened before its normals were found.
std::shared_ptr<CHeightField const> MakeGround()
{
	STerrainData data{ MakeTerrain(GetHills, GetTwoSizes()) };
	Apply(data, SDab{ .centre = Math::IVec2{ 130, 40 }, .radius = 30, .kind = 3u });
	Apply(data, SDab{ .centre = Math::IVec2{ 61 }, .radius = 0, .kind = 5u });  // at no coarser level's sample
	Apply(data, SDab{ .centre = Math::IVec2{ 256, 100 }, .radius = 9, .cuts = true });

	std::shared_ptr<CHeightField const> const pField{ MakeField(data) };
	auto const                                edited{ pField->Edit(Apply(data, SDab{ .centre = Math::IVec2{ 250, 250 }, .radius = 20, .lift = 700 })) };
	EXPECT_TRUE(edited.has_value());

	return *edited;
}

//////////////////////////////////////////////////////////////////////////
std::string WhyRefused(STerrainIndex const& index)
{
	CHeightField field;
	auto const   result{ field.Initialize(index) };

	EXPECT_EQ(result.has_value(), field.GetNodes().size() > 0u);

	return result.has_value() ? std::string{} : result.error();
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// Negative controls: MakeNodes' normals without the ring; GetSamples without the given edges; the patches without the kinds under them.
TEST(TerrainNodeSamplesTest, ANodeIsMadeOfItsSamplesAsItWas)
{
	std::shared_ptr<CHeightField const> const pField{ MakeGround() };
	CHeightField                              index;
	ASSERT_TRUE(index.Initialize(pField->GetIndex()).has_value());
	ASSERT_EQ(index.GetNodes().size(), pField->GetNodes().size());
	EXPECT_EQ(index.GetIndex(), pField->GetIndex());
	EXPECT_EQ(index.GetBounds().max, pField->GetBounds().max);

	uint32_t numDifferent{ 0u };

	for (uint32_t node{ 0u }; node < index.GetNodes().size(); ++node)
	{
		auto const made{ index.MakeNode(node, pField->GetSamples(node)) };
		ASSERT_TRUE(made.has_value()) << made.error();
		numDifferent += IsTheSame(**made, pField->GetNode(node)) ? 0u : 1u;
	}

	EXPECT_EQ(numDifferent, 0u);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: ReadWholeGround that passes over what could not be read.
TEST(TerrainNodeSamplesTest, AWholeGroundIsReadAsItWasOrNotAtAll)
{
	std::shared_ptr<CHeightField const> const pField{ MakeGround() };
	CFieldSource                              source{ pField };

	auto const read{ ReadWholeGround(source, true) };
	ASSERT_TRUE(read.has_value()) << read.error();
	EXPECT_EQ(CountDifferent(**read, *pField), 0u);

	source.Break(pField->GetFirstRoot());
	EXPECT_FALSE(ReadWholeGround(source, true).has_value());
}

//////////////////////////////////////////////////////////////////////////
// Negative controls: Initialize that takes any number of nodes; and any error.
TEST(TerrainNodeSamplesTest, AnIndexThatMakesNoGroundIsRefused)
{
	STerrainIndex const index{ MakeGround()->GetIndex() };
	EXPECT_EQ(WhyRefused(index), "");

	STerrainIndex other{ index };
	other.nodes.pop_back();
	EXPECT_NE(WhyRefused(other), "") << "without its coarsest node";

	other = index;
	std::swap(other.nodes[0], other.nodes[1]);
	EXPECT_NE(WhyRefused(other), "") << "in another order";

	other                = index;
	other.nodes[0].place = Math::IVec2{ 50, 50 };
	EXPECT_NE(WhyRefused(other), "") << "with a tile elsewhere";

	other                = index;
	other.nodes[0].error = std::numeric_limits<float>::quiet_NaN();
	EXPECT_NE(WhyRefused(other), "") << "with an error that is no number";

	other         = index;
	other.spacing = 0.0f;
	EXPECT_NE(WhyRefused(other), "") << "without a scale";
}

//////////////////////////////////////////////////////////////////////////
// Negative control: MakeNode that takes any samples.
TEST(TerrainNodeSamplesTest, SamplesThatAreNoNodesAreRefused)
{
	std::shared_ptr<CHeightField const> const pField{ MakeGround() };
	uint32_t const                            root{ pField->GetFirstRoot() };

	SNodeSamples samples{ pField->GetSamples(root) };
	samples.heights.pop_back();
	EXPECT_FALSE(pField->MakeNode(root, std::move(samples)).has_value());

	samples       = pField->GetSamples(root);
	samples.pGaps = nullptr;
	EXPECT_FALSE(pField->MakeNode(root, std::move(samples)).has_value());

	samples       = pField->GetSamples(0u);
	samples.kinds = std::vector<uint16_t>(7u);
	EXPECT_FALSE(pField->MakeNode(0u, std::move(samples)).has_value());
}
} // namespace Tge::Terrain
