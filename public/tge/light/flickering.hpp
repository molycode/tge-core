#pragma once

#include <tge/light/flicker_moment.hpp>
#include <cstdint>

namespace Tge::Light
{
struct SFlicker;

bool IsSteady(SFlicker const& flicker);

// The same on every machine for one seed and time, with nothing kept in between. Lights of other seeds flicker each on its own.
SFlickerMoment GetFlickerMoment(SFlicker const& flicker, uint32_t seed, double seconds);
} // namespace Tge::Light
