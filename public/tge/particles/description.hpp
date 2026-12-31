#pragma once

#include <tge/particles/emitter.hpp>
#include <tge/reflection/description.hpp>

#include <string_view>
#include <tuple>

namespace Tge::Reflection
{
template <>
struct SDescription<Particles::SEmitter> final
{
	static constexpr std::string_view name{ "particle emitter" };
	static constexpr std::tuple       fields{
		SField{ "effect", &Particles::SEmitter::effect, { .stated = EStated::Required, .asset = "effect" } },
		SField{ "intensity", &Particles::SEmitter::intensity, { .min = 0.0 } },
		SField{ "active", &Particles::SEmitter::active },
	};

	static std::string_view GetFault(Particles::SEmitter const& emitter) { return emitter.effect.empty() ? "has no effect" : ""; }
};
} // namespace Tge::Reflection
