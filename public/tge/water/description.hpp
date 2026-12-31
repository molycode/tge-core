#pragma once

#include <tge/reflection/description.hpp>
#include <tge/water/waves.hpp>

#include <string_view>
#include <tuple>

namespace Tge::Reflection
{
template <>
struct SDescription<Water::SWaves> final
{
	static constexpr std::string_view name{ "waves" };
	static constexpr std::tuple       fields{
		SField{ "fetch", &Water::SWaves::fetch, { .unit = "m", .min = 0.0, .isMinOutside = true } },
		SField{ "depth", &Water::SWaves::depth, { .unit = "m", .min = 0.0, .isMinOutside = true } },
		SField{ "swell", &Water::SWaves::swell, { .min = 0.0, .max = 1.0 } },
		SField{ "choppiness", &Water::SWaves::choppiness, { .min = 0.0 } },
		SField{ "seed", &Water::SWaves::seed },
	};
};
} // namespace Tge::Reflection
