#pragma once

#include "tile_rows.hpp"

#include <cstdint>

namespace Tge::Terrain
{
struct SLevelGaps;
struct STile;

// Those of a node whose every child has no ground.
SLevelGaps MakeEmptyGaps();

// Works out anew what a node's quads over some rows of one of its children's say; two of the child's rows are one of the node's. pFiner is null for a child without finer ones.
// Which rows of the node those are.
STileRows FindLevelGaps(STile const& tile, uint32_t child, STile const& finer, SLevelGaps const* pFiner, STileRows const& finerRows, SLevelGaps& outGaps);
} // namespace Tge::Terrain
