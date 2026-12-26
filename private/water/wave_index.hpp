#pragma once

#include <cstdint>

namespace Tge::Water
{
// How many turns a wave makes across its patch: a grid's second half holds the negative ones.
constexpr int32_t GetWaveIndex(uint32_t const index, uint32_t const resolution)
{
	return static_cast<int32_t>(index) - ((index < resolution / 2u) ? 0 : static_cast<int32_t>(resolution));
}
} // namespace Tge::Water
