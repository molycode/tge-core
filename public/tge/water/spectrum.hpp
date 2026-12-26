#pragma once

#include <cstdint>
#include <span>

namespace Tge
{
namespace Wind
{
struct SWind;
} // namespace Wind

namespace Water
{
struct SWaves;

// One wave of a band as it stands at time 0, laid out for a shader's storage buffer.
struct SWave final
{
	float    real{ 0.0f };       // m
	float    imaginary{ 0.0f };  // m
	uint32_t numTurns{ 0u };     // in one loop of the sea's clock, 0 where the band has no such wave
};

static_assert(sizeof(SWave) == 12);

// What the waves of a band amount to on average, whatever the seed.
struct SBandVariance final
{
	float height{ 0.0f };  // m^2
	float slope{ 0.0f };   // of both axes together
};

// Fills resolution^2 waves, a row for each wave number along Z and in it one for each along X, those past the half being the negative
// ones. A wave is the same at every resolution that holds it.
SBandVariance BuildBand(SWaves const& waves, Wind::SWind const& wind, uint32_t band, uint32_t resolution, std::span<SWave> outWaves);
} // namespace Water
} // namespace Tge
