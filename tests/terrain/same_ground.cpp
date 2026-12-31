#include "same_ground.hpp"

#include <tge/terrain/height_field.hpp>
#include <tge/terrain/level_gaps.hpp>
#include <tge/terrain/node.hpp>
#include <tge/terrain/terrain_data.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <utility>

namespace Tge::Terrain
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

//////////////////////////////////////////////////////////////////////////
std::shared_ptr<CHeightField const> MakeField(STerrainData data)
{
	auto       field{ std::make_shared<CHeightField>() };
	auto const result{ field->Initialize(std::move(data)) };
	EXPECT_TRUE(result.has_value()) << result.error();

	return field;
}
} // namespace Tge::Terrain
