#pragma once

#include <cstdint>

namespace Tge::Terrain
{
struct STile;

bool IsHole(STile const& tile, uint32_t x, uint32_t z);

// Whether one of the tile's own quads that are there has the sample for a corner. Else the sample says nothing: a tool may have left anything there.
bool HasGroundAt(STile const& tile, uint32_t x, uint32_t z);
} // namespace Tge::Terrain
