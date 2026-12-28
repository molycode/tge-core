#pragma once

namespace Tge::Wind
{
// The world's wind: one for everything that moves in it.
struct SWind final
{
	float heading{ 0.0f };    // radians from +X toward +Z, the way it blows to
	float speed{ 5.0f };      // m/s, 10 m above the ground, the mean of its gusts
	float gustiness{ 0.2f };  // how far its speed strays from that, over it: 0.1 at sea, 0.2 over fields, 0.4 between houses

	bool operator==(SWind const&) const = default;
};
} // namespace Tge::Wind
