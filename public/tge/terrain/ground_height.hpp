#pragma once

namespace Tge::Terrain
{
struct SGroundHeight final
{
	float height{ 0.0f };  // m
	float error{ 0.0f };   // m, that the finest ground is at most higher or lower there: 0 where this is it
};
} // namespace Tge::Terrain
