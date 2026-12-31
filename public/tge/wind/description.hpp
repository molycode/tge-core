#pragma once

#include <tge/reflection/description.hpp>
#include <tge/wind/wind.hpp>

#include <string_view>
#include <tuple>

namespace Tge::Reflection
{
template <>
struct SDescription<Wind::SWind> final
{
	static constexpr std::string_view name{ "wind" };
	static constexpr std::tuple       fields{
		SField{ "heading", &Wind::SWind::heading, { .unit = "rad" } },
		SField{ "speed", &Wind::SWind::speed, { .unit = "m/s", .min = 0.0 } },
		SField{ "gustiness", &Wind::SWind::gustiness, { .min = 0.0, .max = 1.0 } },
	};
};
} // namespace Tge::Reflection
