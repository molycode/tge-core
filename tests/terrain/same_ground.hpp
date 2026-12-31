#pragma once

#include <cstdint>
#include <memory>

namespace Tge::Terrain
{
class CHeightField;
struct SNode;
struct STerrainData;

std::shared_ptr<CHeightField const> MakeField(STerrainData data);

// Bit for bit, but for their editions.
bool     IsTheSame(SNode const& one, SNode const& other);
uint32_t CountDifferent(CHeightField const& one, CHeightField const& other);
} // namespace Tge::Terrain
