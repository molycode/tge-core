#pragma once

#include <cstdint>

namespace Tge::Water
{
// The sea repeats after this: every wave makes a whole number of turns in it.
inline constexpr double LoopSeconds{ 1024.0 };

// Where in the loop a time lies, in 2^-32 of it. A wave's turns times this, wrapped at 32 bits, is its phase to the bit, on the
// CPU and in a shader alike.
uint32_t GetLoopFraction(double seconds);
} // namespace Tge::Water
