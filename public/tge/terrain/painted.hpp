#pragma once

#include <cstdint>

namespace Tge::Terrain
{
struct STile;

// Whether a hand has laid the kinds of a tile's sample, which no rule changes then. Tiles that share a sample are to say the same of it.
bool IsPainted(STile const& tile, uint32_t sample);
void SetPainted(STile& tile, uint32_t sample, bool isPainted);
} // namespace Tge::Terrain
