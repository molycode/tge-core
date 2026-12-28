#pragma once

#include <tge/math/constants.hpp>
#include <tge/math/types.hpp>

namespace Tge::Light
{
// What a flicker makes of its light at one moment.
struct SFlickerMoment final
{
	float      intensity{ 1.0f };           // times the light's own
	Math::Vec3 offset{ Math::Vec3Zero };  // m, of its middle

	bool operator==(SFlickerMoment const&) const = default;
};
} // namespace Tge::Light
