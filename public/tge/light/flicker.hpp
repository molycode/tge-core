#pragma once

namespace Tge::Light
{
// How unsteady a light is, as a flame's is. Without an amount and a sway it is steady, and so it is at a rate of 0.
struct SFlicker final
{
	float amount{ 0.0f };  // [0, 1] of the intensity: the most it strays from that, to either side. The mean stays
	float rate{ 6.0f };    // Hz, of its fastest part
	float sway{ 0.0f };    // m, the most the light's middle strays along each axis

	bool operator==(SFlicker const&) const = default;
};
} // namespace Tge::Light
