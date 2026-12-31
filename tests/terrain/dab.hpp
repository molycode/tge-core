#pragma once

#include <tge/math/types.hpp>
#include <cstdint>
#include <vector>

namespace Tge::Terrain
{
struct STerrainData;
struct STile;

// A round place that is lifted, painted or cut out, over whatever tiles it reaches: in steps of the terrain from its origin.
struct SDab final
{
	Math::IVec2 centre{ 0 };
	int32_t     radius{ 0 };
	int32_t     lift{ 0 };
	uint32_t    kind{ 0u };
	bool        cuts{ false };
};

// Those that it changes, as they are then in the data too.
std::vector<STile> Apply(STerrainData& data, SDab const& dab);
} // namespace Tge::Terrain
