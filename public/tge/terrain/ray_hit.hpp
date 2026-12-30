#pragma once

#include <tge/math/constants.hpp>
#include <tge/math/types.hpp>

namespace Tge::Terrain
{
struct SRayHit final
{
	float      distance{ 0.0f };             // along the ray, in lengths of its direction
	Math::Vec3 normal{ Math::Vec3Zero };     // of the triangle, up whichever side was met
};
} // namespace Tge::Terrain
