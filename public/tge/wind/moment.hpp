#pragma once

#include <tge/math/types.hpp>
#include <tge/wind/gusts.hpp>
#include <tge/wind/wind.hpp>
#include <array>

namespace Tge::Wind
{
// The wind at one moment, from which it follows at every place: plain data, for a shader or another machine.
struct SWindMoment final
{
	SWind                                wind{};
	std::array<Math::Vec2, NumGustSizes> carried{};  // m along (x, z) that it has carried the gusts of each size, within their repeat
	float                                way{ 0.0f };  // m it has blown, whichever way, within the same repeat: what flutters in it does so by this

	bool operator==(SWindMoment const&) const = default;
};
} // namespace Tge::Wind
