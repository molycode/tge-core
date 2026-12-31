#pragma once

#include <tge/probe/adjustment_volume.hpp>
#include <tge/reflection/description.hpp>

#include <array>
#include <string_view>
#include <tuple>
#include <utility>

namespace Tge::Reflection
{
template <>
struct SDescription<Probe::SAdjustmentVolume::EMode> final
{
	using EMode = Probe::SAdjustmentVolume::EMode;

	static constexpr std::string_view name{ "probe adjustment mode" };
	static constexpr std::array       names{ std::pair{ std::string_view{ "exclude" }, EMode::Exclude },
		                                     std::pair{ std::string_view{ "forceActive" }, EMode::ForceActive } };
};

template <>
struct SDescription<Probe::SAdjustmentVolume::EShape> final
{
	using EShape = Probe::SAdjustmentVolume::EShape;

	static constexpr std::string_view name{ "probe adjustment shape" };
	static constexpr std::array       names{ std::pair{ std::string_view{ "box" }, EShape::Box },
		                                     std::pair{ std::string_view{ "sphere" }, EShape::Sphere } };
};

// The mode is required: a guessed one would turn the volume's effect around.
template <>
struct SDescription<Probe::SAdjustmentVolume> final
{
	static constexpr std::string_view name{ "probe adjustment volume" };
	static constexpr std::tuple       fields{
		SField{ "mode", &Probe::SAdjustmentVolume::mode, { .stated = EStated::Required } },
		SField{ "shape", &Probe::SAdjustmentVolume::shape, { .stated = EStated::Required } },
		SField{ "halfExtents", &Probe::SAdjustmentVolume::halfExtents, { .unit = "m" } },
		SField{ "radius", &Probe::SAdjustmentVolume::radius, { .unit = "m" } },
	};
};
} // namespace Tge::Reflection
