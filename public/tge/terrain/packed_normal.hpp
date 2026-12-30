#pragma once

#include <cstdint>

namespace Tge::Terrain
{
// A unit vector's x and z, of 32767. It points up, so its y is what they leave. Eight bits would show as steps on smooth ground
// under a low sun.
struct SPackedNormal final
{
	int16_t x{ 0 };
	int16_t z{ 0 };

	bool operator==(SPackedNormal const&) const = default;
};
} // namespace Tge::Terrain
