#pragma once

#include <cstdint>

namespace Tge::Terrain
{
// A unit vector's x and z, of 127. It points up, so its y is what they leave.
struct SPackedNormal final
{
	int8_t x{ 0 };
	int8_t z{ 0 };

	bool operator==(SPackedNormal const&) const = default;
};
} // namespace Tge::Terrain
