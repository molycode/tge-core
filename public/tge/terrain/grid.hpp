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

// Some 19 km at half a metre, with the coarser levels: what is known of them without their samples stays in memory.
constexpr uint32_t MaxNodes{ 131'072u };

// The most a level has where no further one is made of it: two tiles on either side of the origin never lie under one.
constexpr uint32_t MaxCoarsestNodes{ 4u };

// The scale a ground may have, m: between two samples, and over or under the origin.
constexpr float MinSpacing{ 0.001f };
constexpr float MaxSpacing{ 10'000.0f };
constexpr float MaxHeight{ 1.0e6f };
} // namespace Tge::Terrain
