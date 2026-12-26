#pragma once

#include <array>
#include <cstdint>

namespace Tge::Water
{
// The sea is the sum of square patches that repeat, each with the waves of one band of lengths. Their sizes are the same for
// every wind, so that a wind that changes makes no jump to another sea.
inline constexpr uint32_t                    NumBands{ 4u };
inline constexpr std::array<float, NumBands> BandSizes{ 2000.0f, 288.0f, 42.0f, 6.0f };  // m
inline constexpr float                       NumWavesAtHandover{ 6.0f };                 // of the longest wave, across every patch but the first
} // namespace Tge::Water
