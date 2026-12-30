#pragma once

#include <cstdint>

namespace Tge::Terrain
{
// A tile's ground whatever its size: this many quads a side, and one sample more, which it shares with its neighbour.
constexpr uint32_t QuadsPerTile{ 128u };
constexpr uint32_t SamplesPerSide{ QuadsPerTile + 1u };
constexpr uint32_t SamplesPerTile{ SamplesPerSide * SamplesPerSide };

// What is drawn at once.
constexpr uint32_t QuadsPerPatch{ 32u };
constexpr uint32_t PatchesPerSide{ QuadsPerTile / QuadsPerPatch };
constexpr uint32_t PatchesPerTile{ PatchesPerSide * PatchesPerSide };

// A bit a quad, row by row.
constexpr uint32_t HoleWordsPerRow{ QuadsPerTile / 32u };
constexpr uint32_t HoleWordsPerTile{ HoleWordsPerRow * QuadsPerTile };

// A bit a sample.
constexpr uint32_t PaintedWordsPerTile{ (SamplesPerTile + 31u) / 32u };

// What a texture array of any desktop card has layers for: 4 km at a metre, with its coarser levels, takes 1364.
constexpr uint32_t MaxNodes{ 2048u };
} // namespace Tge::Terrain
