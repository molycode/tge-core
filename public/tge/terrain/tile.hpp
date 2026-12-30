#pragma once

#include <tge/math/types.hpp>
#include <cstdint>
#include <vector>

namespace Tge::Terrain
{
// A square of ground. Its samples lie 2^level steps of the terrain apart.
struct STile final
{
	Math::IVec2           place{ 0 };    // its least x and z, in tiles of its own size from the terrain's origin
	uint32_t              level{ 0u };
	std::vector<uint16_t> heights;       // SamplesPerTile of them, a row along x after the other
	std::vector<uint32_t> holes;         // HoleWordsPerTile, a bit set where a quad is missing; empty where none is
	std::vector<uint16_t> kinds{};       // of the ground: SamplesPerTile of PackKinds; empty where all of it is kind 0
	std::vector<uint32_t> painted{};     // PaintedWordsPerTile, a bit set where a hand laid the kinds and no rule does; empty where all of it goes by the rules

	bool operator==(STile const&) const = default;
};
} // namespace Tge::Terrain
