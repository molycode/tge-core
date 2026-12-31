#pragma once

#include <tge/light/flicker.hpp>
#include <tge/light/light.hpp>
#include <tge/reflection/description.hpp>

#include <array>
#include <string_view>
#include <tuple>
#include <utility>

namespace Tge::Reflection
{
template <>
struct SDescription<Light::SLight::EType> final
{
	using EType = Light::SLight::EType;

	static constexpr std::string_view name{ "light type" };
	static constexpr std::array       names{ std::pair{ std::string_view{ "directional" }, EType::Directional },
		                                     std::pair{ std::string_view{ "point" }, EType::Point },
		                                     std::pair{ std::string_view{ "spot" }, EType::Spot },
		                                     std::pair{ std::string_view{ "tube" }, EType::Tube },
		                                     std::pair{ std::string_view{ "rect" }, EType::Rect },
		                                     std::pair{ std::string_view{ "disc" }, EType::Disc } };
};

template <>
struct SDescription<Light::SFlicker> final
{
	static constexpr std::string_view name{ "flicker" };
	static constexpr std::tuple       fields{
		SField{ "amount", &Light::SFlicker::amount },
		SField{ "rate", &Light::SFlicker::rate },
		SField{ "sway", &Light::SFlicker::sway, { .unit = "m" } },
	};
};

template <>
struct SDescription<Light::SLight> final
{
	static constexpr std::string_view name{ "light" };
	static constexpr std::tuple       fields{
		SField{ "type", &Light::SLight::type, { .stated = EStated::Always } },
		SField{ "color", &Light::SLight::color, { .isColor = true } },
		SField{ "intensity", &Light::SLight::intensity },
		SField{ "range", &Light::SLight::range, { .unit = "m" } },
		SField{ "innerConeAngle", &Light::SLight::innerConeAngle, { .unit = "rad" } },
		SField{ "outerConeAngle", &Light::SLight::outerConeAngle, { .unit = "rad" } },
		SField{ "sourceRadius", &Light::SLight::sourceRadius, { .unit = "m" } },
		SField{ "halfWidth", &Light::SLight::halfWidth, { .unit = "m" } },
		SField{ "halfHeight", &Light::SLight::halfHeight, { .unit = "m" } },
		SField{ "roll", &Light::SLight::roll, { .unit = "rad" } },
		SField{ "specularScale", &Light::SLight::specularScale },
		SField{ "volumetricScale", &Light::SLight::volumetricScale },
		SField{ "flicker", &Light::SLight::flicker },
		SField{ "channels", &Light::SLight::channels },
		SField{ "castsShadows", &Light::SLight::castsShadows },
	};
};
} // namespace Tge::Reflection
