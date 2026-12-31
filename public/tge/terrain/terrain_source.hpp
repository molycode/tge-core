#pragma once

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

namespace Tge::Terrain
{
struct SNodeSamples;
struct STerrainIndex;

// Where a ground's samples lie while no field has them. It says the same whenever it is asked, and any number of threads may ask it at once.
class ITerrainSource
{
public:

	virtual ~ITerrainSource() = default;

	virtual STerrainIndex const& GetIndex() const = 0;

	// Of the finer nodes under one, those there are in the order of SNode::children; under InvalidIndex of the coarsest level's. Why not, where they cannot be had.
	// withFurthest: with all of the gaps, as an edit of the ground asks for them.
	virtual std::expected<std::vector<SNodeSamples>, std::string> Read(uint32_t family, bool withFurthest) const = 0;
};
} // namespace Tge::Terrain
