#include <tge/water/spectrum.hpp>

#include "dispersion.hpp"
#include "energy.hpp"
#include "wave_index.hpp"
#include <tge/assert.hpp>
#include <tge/math/constants.hpp>
#include <tge/math/types.hpp>
#include <tge/water/bands.hpp>
#include <tge/water/clock.hpp>
#include <tge/water/waves.hpp>
#include <tge/wind/wind.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

// The formulas, their sources and which of them are misprinted there: docs/water.md.
namespace Tge::Water
{
namespace
{
using Real = Math::SConstants<double>;

// Over the octaves of a frequency's ratio to the peak.
constexpr uint32_t NumSpreadingEntries{ 128u };
constexpr double   FirstOctave{ -6.0 };
constexpr double   EntriesPerOctave{ 8.0 };

// How a frequency's energy is spread over headings: Donelan-Banner's, drawn together by Horvath's swell.
struct SSpreading final
{
	std::array<double, NumSpreadingEntries> sums{};  // of the shape over the circle
	double                                  swell{ 0.0 };
};

//////////////////////////////////////////////////////////////////////////
double GetSpreadingShape(double const swell, double const ratio, double const angle)
{
	double beta{ 0.0 };

	if (ratio < 0.95)
	{
		beta = 2.61 * std::pow(ratio, 1.3);
	}
	else if (ratio < 1.6)
	{
		beta = 2.28 * std::pow(ratio, -1.3);
	}
	else
	{
		beta = std::pow(10.0, -0.4 + 0.8393 * std::exp(-0.567 * std::log(ratio * ratio)));
	}

	double const sech{ 1.0 / std::cosh(beta * angle) };
	double const drawnTogether{ 32.0 * std::tanh(1.0 / ratio) * swell * swell };

	return beta / (2.0 * std::tanh(beta * Real::Pi)) * sech * sech * std::pow(std::abs(std::cos(0.5 * angle)), drawnTogether);
}

//////////////////////////////////////////////////////////////////////////
SSpreading DescribeSpreading(double const swell)
{
	constexpr uint32_t NumSteps{ 256u };

	SSpreading spreading{ .swell = swell };

	for (uint32_t i = 0u; i < NumSpreadingEntries; ++i)
	{
		double const ratio{ std::exp2(FirstOctave + i / EntriesPerOctave) };
		double       sum{ 0.0 };

		for (uint32_t step = 0u; step < NumSteps; ++step)
		{
			sum += GetSpreadingShape(swell, ratio, Real::Pi * (2.0 * (step + 0.5) / NumSteps - 1.0));
		}

		spreading.sums[i] = sum * Real::TwoPi / NumSteps;
	}

	return spreading;
}

//////////////////////////////////////////////////////////////////////////
double GetSpreading(SSpreading const& spreading, double const ratio, double const angle)
{
	double const   position{ std::clamp((std::log2(ratio) - FirstOctave) * EntriesPerOctave, 0.0, NumSpreadingEntries - 1.001) };
	uint32_t const entry{ static_cast<uint32_t>(position) };
	double const   sum{ std::lerp(spreading.sums[entry], spreading.sums[entry + 1u], position - entry) };

	return GetSpreadingShape(spreading.swell, ratio, angle) / sum;
}

//////////////////////////////////////////////////////////////////////////
constexpr uint64_t Mix(uint64_t value)
{
	value = (value ^ (value >> 30u)) * 0xBF58476D1CE4E5B9ull;
	value = (value ^ (value >> 27u)) * 0x94D049BB133111EBull;

	return value ^ (value >> 31u);
}

// Two normal numbers that belong to the wave itself, not to its turn in a sequence.
//////////////////////////////////////////////////////////////////////////
Math::DVec2 GetNormalPair(uint32_t const seed, uint32_t const band, int32_t const x, int32_t const z)
{
	constexpr uint64_t Step{ 0x9E3779B97F4A7C15ull };

	uint64_t const sea{ Mix(((static_cast<uint64_t>(seed) << 32u) | band) + Step) };
	uint64_t const wave{ (static_cast<uint64_t>(static_cast<uint32_t>(z)) << 32u) | static_cast<uint32_t>(x) };
	uint64_t const first{ Mix(sea ^ Mix(wave + Step)) };
	uint64_t const second{ Mix(first + Step) };
	double const   radius{ std::sqrt(-2.0 * std::log(static_cast<double>((first >> 11u) + 1u) * 0x1p-53)) };
	double const   angle{ Real::TwoPi * static_cast<double>(second >> 11u) * 0x1p-53 };

	return Math::DVec2{ radius * std::cos(angle), radius * std::sin(angle) };
}

//////////////////////////////////////////////////////////////////////////
constexpr double GetHandover(uint32_t const band)
{
	return Real::TwoPi * NumWavesAtHandover / BandSizes[band];
}
} // namespace

//////////////////////////////////////////////////////////////////////////
SBandVariance BuildBand(SWaves const& waves, Wind::SWind const& wind, uint32_t const band, uint32_t const resolution, std::span<SWave> const outWaves)
{
	TGE_ASSERT(band < NumBands, "A sea has no such band");
	TGE_ASSERT(outWaves.size() == static_cast<size_t>(resolution) * resolution, "A band's waves fill a square");

	std::ranges::fill(outWaves, SWave{});

	Math::DVec2 variance{ 0.0 };

	if (wind.speed > 0.0f)
	{
		SEnergy const     energy{ DescribeEnergy(wind.speed, waves) };
		SSpreading const  spreading{ DescribeSpreading(waves.swell) };
		Math::DVec2 const heading{ std::cos(static_cast<double>(wind.heading)), std::sin(static_cast<double>(wind.heading)) };
		double const      step{ Real::TwoPi / BandSizes[band] };
		double const      first{ (band == 0u) ? 0.0 : GetHandover(band) };
		double const      last{ (band + 1u < NumBands) ? GetHandover(band + 1u) : std::numeric_limits<double>::infinity() };

		for (uint32_t row = 0u; row < resolution; ++row)
		{
			for (uint32_t column = 0u; column < resolution; ++column)
			{
				int32_t const     x{ GetWaveIndex(column, resolution) };
				int32_t const     z{ GetWaveIndex(row, resolution) };
				Math::DVec2 const waveVector{ x * step, z * step };
				double const      waveNumber{ std::hypot(waveVector.x, waveVector.y) };

				// The waves of half the resolution have no opposite in the grid, without which their shift is not real.
				bool const hasOpposite{ row != resolution / 2u && column != resolution / 2u };

				if (hasOpposite && waveNumber > 0.0 && waveNumber >= first && waveNumber < last)
				{
					SDispersion const dispersion{ Disperse(waveNumber, waves.depth) };
					double const      angle{ std::atan2(heading.x * waveVector.y - heading.y * waveVector.x,
						                                heading.x * waveVector.x + heading.y * waveVector.y) };
					double const      density{ GetEnergy(energy, dispersion.frequency) * GetSpreading(spreading, dispersion.frequency / energy.peak, angle)
						                       * dispersion.groupSpeed / waveNumber };
					double const      waveVariance{ density * step * step };
					Math::DVec2 const amplitude{ 0.5 * std::sqrt(waveVariance) * GetNormalPair(waves.seed, band, x, z) };

					outWaves[static_cast<size_t>(row) * resolution + column] =
						SWave{ .real      = static_cast<float>(amplitude.x),
						       .imaginary = static_cast<float>(amplitude.y),
						       .numTurns  = static_cast<uint32_t>(std::max(1l, std::lround(dispersion.frequency * LoopSeconds / Real::TwoPi))) };

					variance += waveVariance * Math::DVec2{ 1.0, waveNumber * waveNumber };
				}
			}
		}
	}

	return SBandVariance{ .height = static_cast<float>(variance.x), .slope = static_cast<float>(variance.y) };
}
} // namespace Tge::Water
