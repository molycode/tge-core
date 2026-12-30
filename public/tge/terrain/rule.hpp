#pragma once

#include <cstdint>
#include <limits>

namespace Tge::Terrain
{
// Where a kind of ground lies by itself: between two slopes and between two heights, each border as wide as it is told.
struct SRule final
{
	uint32_t kind{ 0u };
	float    leastSlope{ 0.0f };   // degrees from level, up to 90
	float    mostSlope{ 90.0f };
	float    slopeBlend{ 5.0f };
	float    leastHeight{ -std::numeric_limits<float>::infinity() };  // m from the terrain's origin
	float    mostHeight{ std::numeric_limits<float>::infinity() };
	float    heightBlend{ 1.0f };  // m

	bool operator==(SRule const&) const = default;
};
} // namespace Tge::Terrain
