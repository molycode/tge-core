#pragma once

#include <tge/terrain/grid.hpp>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace Tge::Terrain
{
// How far the ground of all finer levels lies over and under a node's own, at most, by its quads, row by row: a bound, as the gaps between one level and
// the next are added up, and never more than from the quad's furthest corner to the furthest sample of the finest ground there.
struct SLevelGaps final
{
	std::vector<uint16_t> over;     // in half steps of the heights, MostGap where it is that or more
	std::vector<uint16_t> under;
	std::vector<uint16_t> highest;  // of the finest ground there, or 0 where that is all holes
	std::vector<uint16_t> lowest;   // or the largest there is

	bool operator==(SLevelGaps const&) const = default;
};

constexpr uint16_t MostGap{ std::numeric_limits<uint16_t>::max() };

// Of a gap that has no room in 16 bits as far as any may be.
constexpr int32_t GetHalfSteps(uint16_t const gap)
{
	return (gap == MostGap) ? 2 * int32_t{ std::numeric_limits<uint16_t>::max() } : int32_t{ gap };
}

// Of a row of a node's samples, in half steps: the widest of the quads round each.
void SpreadGaps(std::span<uint16_t const> gaps, uint32_t z, std::span<int32_t, SamplesPerSide> outSamples);
} // namespace Tge::Terrain
