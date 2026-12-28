#pragma once

#include <tge/math/types.hpp>

namespace Tge::Wind
{
struct SWind;
struct SWindMoment;

// The way it blows to, along (x, z).
Math::Vec2 GetDirection(SWind const& wind);

// m/s, at a place (x, z) in m and at every height over it. Its mean over time is the wind's.
Math::Vec3 GetVelocity(SWindMoment const& moment, Math::Vec2 const& place);

// m/s that it is nowhere faster than.
float GetMaxSpeed(SWind const& wind);
} // namespace Tge::Wind
