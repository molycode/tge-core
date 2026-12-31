#pragma once

#include <tge/math/types.hpp>
#include <tge/terrain/side.hpp>
#include <array>
#include <cstdint>
#include <vector>

namespace Tge::Terrain
{
// How a field is cut into nodes, whatever their heights.
struct SLayout final
{
	std::vector<uint32_t>                       levelStarts;     // one a level, and the number of nodes
	std::vector<Math::IVec2>                    places;          // by node, in tiles of its own size
	std::vector<uint8_t>                        isLeaf;          // by node
	std::vector<std::array<uint32_t, NumSides>> coarserBesides;  // by node, of the level after its own the one beyond each side, or InvalidIndex
	Math::DVec2                                 least{ 0.0 };    // of all tiles, in steps of the finest samples
	Math::DVec2                                 most{ 0.0 };
};
} // namespace Tge::Terrain
