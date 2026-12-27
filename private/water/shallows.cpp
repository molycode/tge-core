#include <tge/water/shallows.hpp>

#include "dispersion.hpp"
#include "energy.hpp"
#include <tge/math/constants.hpp>
#include <tge/math/functions.hpp>
#include <tge/water/waves.hpp>
#include <tge/wind/wind.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

// The formulas and their sources: docs/water.md.
namespace Tge::Water
{
namespace
{
using Real = Math::SConstants<double>;

constexpr double   MostOfDepth{ 0.8 };        // a wave's height, where it breaks
constexpr double   CrestInTwoPercent{ 1.0 };  // of the waves' root mean square height, over the level
constexpr double   LeastPeakShare{ 0.5 };     // of the peak's frequency, under which there is no energy to speak of
constexpr double   ShortestWave{ 0.05 };      // m
constexpr uint32_t NumFrequencies{ 512u };

// A slice of the spectrum as it is out at sea.
struct SSlice final
{
	uint32_t band{ 0u };
	double   frequency{ 0.0 };  // rad/s
	double   variance{ 0.0 };   // m^2, were the water without a bed
};

//////////////////////////////////////////////////////////////////////////
uint32_t FindBand(double const waveNumber)
{
	uint32_t band{ 0u };

	while (band + 1u < NumBands && waveNumber >= Real::TwoPi * NumWavesAtHandover / BandSizes[band + 1u])
	{
		++band;
	}

	return band;
}

//////////////////////////////////////////////////////////////////////////
std::vector<SSlice> SliceSpectrum(SEnergy const& energy, double const depth)
{
	double const first{ LeastPeakShare * energy.peak };
	double const last{ std::max(Disperse(Real::TwoPi / ShortestWave, depth).frequency, 2.0 * energy.peak) };
	double const ratio{ std::pow(last / first, 1.0 / NumFrequencies) };

	std::vector<SSlice> slices(NumFrequencies);
	double              waveNumber{ first * first / Gravity };

	for (uint32_t i = 0u; i < NumFrequencies; ++i)
	{
		double const frequency{ first * std::pow(ratio, i + 0.5) };

		// Newton's rounds, from the last slice's wave on.
		for (uint32_t round = 0u; round < 8u; ++round)
		{
			SDispersion const dispersion{ Disperse(waveNumber, depth) };
			waveNumber = std::max(waveNumber + (frequency - dispersion.frequency) / dispersion.groupSpeed, 0.5 * waveNumber);
		}

		double const depthShare{ GetDepthShare(frequency * energy.depthScale) };

		slices[i] = SSlice{ .band      = FindBand(waveNumber),
			                .frequency = frequency,
			                .variance  = GetEnergy(energy, frequency) / depthShare * frequency * (std::sqrt(ratio) - 1.0 / std::sqrt(ratio)) };
	}

	return slices;
}

//////////////////////////////////////////////////////////////////////////
std::array<double, NumBands> SumBands(std::vector<SSlice> const& slices, double const depth)
{
	std::array<double, NumBands> variances{};
	double const                 depthScale{ std::sqrt(std::max(depth, 0.0) / Gravity) };

	for (SSlice const& slice : slices)
	{
		variances[slice.band] += slice.variance * GetDepthShare(slice.frequency * depthScale);
	}

	return variances;
}

// The share of waves that break, of what their height is to the most the depth lets stand (Battjes and Janssen, 1978).
//////////////////////////////////////////////////////////////////////////
double GetBrokenShare(double const height)
{
	double share{ 1.0 };

	if (height < 1.0)
	{
		double low{ 0.0 };
		double high{ 1.0 };

		for (uint32_t round = 0u; round < 40u; ++round)
		{
			share = 0.5 * (low + high);

			// (1 - share) / -ln(share) rises with the share.
			if (1.0 - share < -std::log(share) * height * height)
			{
				low = share;
			}
			else
			{
				high = share;
			}
		}
	}

	return share;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
SShallows DescribeShallows(SWaves const& waves, Wind::SWind const& wind)
{
	SShallows shallows{};

	if (wind.speed > 0.0f)
	{
		SEnergy const                      energy{ DescribeEnergy(wind.speed, waves) };
		std::vector<SSlice> const          slices{ SliceSpectrum(energy, waves.depth) };
		std::array<double, NumBands> const atSea{ SumBands(slices, waves.depth) };
		double const                       variance{ std::ranges::fold_left(atSea, 0.0, std::plus{}) };
		double const                       heightAtSea{ std::sqrt(8.0 * variance) };

		// How far waves run up a flat beach (Stockdon and others, 2006), and from what depth over it the crests of two waves in a hundred do.
		double const longest{ Real::TwoPi * Gravity / (energy.peak * energy.peak) };
		double const runUp{ 0.043 * std::sqrt(4.0 * std::sqrt(variance) * longest) };
		double const reach{ runUp * (1.0 + 1.0 / (CrestInTwoPercent * MostOfDepth)) };

		// Waves feel the bed up to four times gravity over their frequency's square.
		double const lowest{ LeastPeakShare * energy.peak };
		double const deepest{ std::min(4.0 * Gravity / (lowest * lowest), static_cast<double>(waves.depth)) };
		double const peakNumber{ energy.peak * energy.peak / Gravity };

		shallows.reach   = static_cast<float>(reach);
		shallows.deepest = static_cast<float>(deepest);

		for (uint32_t i = 0u; i < SShallows::NumSteps; ++i)
		{
			double const                       step{ static_cast<double>(i) / (SShallows::NumSteps - 1u) };
			double const                       depth{ step * step * (deepest + reach) };
			std::array<double, NumBands> const here{ SumBands(slices, depth) };
			double const                       height{ std::sqrt(8.0 * std::ranges::fold_left(here, 0.0, std::plus{})) };
			double const                       most{ 0.88 / peakNumber * std::tanh(MostOfDepth / 0.88 * peakNumber * depth) };
			double const                       held{ (height > most) ? most / height : 1.0 };

			for (uint32_t band = 0u; band < NumBands; ++band)
			{
				shallows.steps[i].shares[band] = (atSea[band] > 0.0) ? static_cast<float>(held * std::min(std::sqrt(here[band] / atSea[band]), 1.0)) : 0.0f;
			}

			// Of the waves as they come in: what the depth has flattened no longer tells how many of them broke.
			shallows.steps[i].broken = (most > 0.0) ? static_cast<float>(GetBrokenShare(heightAtSea / most)) : 1.0f;
		}
	}

	return shallows;
}

//////////////////////////////////////////////////////////////////////////
float FindStep(SShallows const& shallows, float const depth)
{
	float const span{ shallows.deepest + shallows.reach };
	float const share{ (span > 0.0f) ? Math::Clamp((depth + shallows.reach) / span, 0.0f, 1.0f) : 0.0f };

	return Math::Sqrt(share) * static_cast<float>(SShallows::NumSteps - 1u);
}

//////////////////////////////////////////////////////////////////////////
SShoal GetShoal(SShallows const& shallows, float const depth)
{
	float const    step{ FindStep(shallows, depth) };
	uint32_t const first{ Math::Min(static_cast<uint32_t>(step), SShallows::NumSteps - 2u) };
	float const    between{ step - static_cast<float>(first) };
	SShoal const&  before{ shallows.steps[first] };
	SShoal const&  after{ shallows.steps[first + 1u] };

	SShoal shoal{};
	shoal.broken = std::lerp(before.broken, after.broken, between);

	for (uint32_t band = 0u; band < NumBands; ++band)
	{
		shoal.shares[band] = std::lerp(before.shares[band], after.shares[band], between);
	}

	return shoal;
}
} // namespace Tge::Water
