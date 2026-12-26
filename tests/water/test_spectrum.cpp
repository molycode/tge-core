#include <gtest/gtest.h>

#include <tge/math/constants.hpp>
#include <tge/water/bands.hpp>
#include <tge/water/spectrum.hpp>
#include <tge/water/waves.hpp>
#include <tge/wind/wind.hpp>

#include <array>
#include <cmath>
#include <format>
#include <vector>

namespace Tge::Water
{
namespace
{
constexpr uint32_t Resolution{ 256u };

// The spectrum integrated over its wave numbers down to waves of 4.7 cm, by a program apart from this code.
struct SReference final
{
	float windSpeed;
	float fetch;
	float depth;
	float significantHeight;
	float slopeVariance;
};

constexpr std::array References{ SReference{ 3.0f, 100'000.0f, 10'000.0f, 0.7354f, 0.01830f },  SReference{ 8.0f, 100'000.0f, 10'000.0f, 1.7547f, 0.03116f },
	                             SReference{ 12.0f, 300'000.0f, 10'000.0f, 4.6337f, 0.03354f }, SReference{ 18.0f, 500'000.0f, 10'000.0f, 8.8218f, 0.03862f },
	                             SReference{ 12.0f, 300'000.0f, 10.0f, 2.6184f, 0.03168f },     SReference{ 12.0f, 300'000.0f, 3.0f, 1.5036f, 0.02951f } };

//////////////////////////////////////////////////////////////////////////
SBandVariance GetSeaVariance(SWaves const& waves, Wind::SWind const& wind)
{
	std::vector<SWave> grid(Resolution * Resolution);
	SBandVariance      sum;

	for (uint32_t band = 0u; band < NumBands; ++band)
	{
		SBandVariance const variance{ BuildBand(waves, wind, band, Resolution, grid) };
		sum.height += variance.height;
		sum.slope  += variance.slope;
	}

	return sum;
}
} // namespace

// Negative control: the peak's frequency without its cube root, or the group speed as Horvath prints it.
//////////////////////////////////////////////////////////////////////////
TEST(Spectrum, TheSeaIsAsHighAsItsSpectrum)
{
	// In 3 m of water the peak lies on a handover, where a patch has few waves for so narrow a spread of headings: 3.5 % with the wind along an axis.
	constexpr float MaxDeviation{ 0.05f };

	for (SReference const& reference : References)
	{
		SBandVariance const variance{ GetSeaVariance(SWaves{ .fetch = reference.fetch, .depth = reference.depth }, Wind::SWind{ .speed = reference.windSpeed }) };

		EXPECT_NEAR(4.0f * std::sqrt(variance.height) / reference.significantHeight, 1.0f, MaxDeviation)
			<< std::format("{} m/s in {} m of water", reference.windSpeed, reference.depth);
	}
}

// Negative control: a handover that gives a wave to two bands, or to none.
//////////////////////////////////////////////////////////////////////////
TEST(Spectrum, TheSeaIsAsRoughAsItsSpectrum)
{
	for (SReference const& reference : References)
	{
		SBandVariance const variance{ GetSeaVariance(SWaves{ .fetch = reference.fetch, .depth = reference.depth }, Wind::SWind{ .speed = reference.windSpeed }) };

		EXPECT_NEAR(variance.slope / reference.slopeVariance, 1.0f, 0.06f)
			<< std::format("{} m/s in {} m of water", reference.windSpeed, reference.depth);
	}
}

// Negative control: the amplitude without its half.
//////////////////////////////////////////////////////////////////////////
TEST(Spectrum, TheDrawnWavesAmountToTheVariance)
{
	constexpr uint32_t Band{ 3u };

	std::vector<SWave>  grid(Resolution * Resolution);
	SBandVariance const variance{ BuildBand(SWaves{}, Wind::SWind{ .speed = 8.0f }, Band, Resolution, grid) };
	double              slope{ 0.0 };

	for (uint32_t i = 0u; i < grid.size(); ++i)
	{
		double const x{ i % Resolution - ((i % Resolution < 128u) ? 0.0 : 256.0) };
		double const z{ i / Resolution - ((i / Resolution < 128u) ? 0.0 : 256.0) };
		double const waveNumber{ std::hypot(x, z) * Math::SConstants<double>::TwoPi / BandSizes[Band] };

		slope += 2.0 * waveNumber * waveNumber * (grid[i].real * grid[i].real + grid[i].imaginary * grid[i].imaginary);
	}

	EXPECT_NEAR(slope / variance.slope, 1.0, 0.03);
}

// Negative control: the random numbers taken in the order of the grid.
//////////////////////////////////////////////////////////////////////////
TEST(Spectrum, AWaveIsTheSameAtEveryResolution)
{
	std::vector<SWave> fine(256u * 256u);
	std::vector<SWave> coarse(128u * 128u);
	uint32_t           numDifferent{ 0u };

	BuildBand(SWaves{}, Wind::SWind{ .speed = 8.0f }, 1u, 256u, fine);
	BuildBand(SWaves{}, Wind::SWind{ .speed = 8.0f }, 1u, 128u, coarse);

	for (uint32_t i = 0u; i < coarse.size(); ++i)
	{
		uint32_t const row{ i / 128u + ((i / 128u < 64u) ? 0u : 128u) };
		uint32_t const column{ i % 128u + ((i % 128u < 64u) ? 0u : 128u) };
		SWave const&   other{ fine[row * 256u + column] };

		numDifferent += (coarse[i].real != other.real || coarse[i].imaginary != other.imaginary || coarse[i].numTurns != other.numTurns) ? 1u : 0u;
	}

	EXPECT_EQ(numDifferent, 0u);
}

// Negative control: the spreading not divided by its sum.
//////////////////////////////////////////////////////////////////////////
TEST(Spectrum, ASwellTurnsWavesAndAddsNone)
{
	Wind::SWind const wind{ .speed = 8.0f };

	EXPECT_NEAR(GetSeaVariance(SWaves{ .swell = 0.8f }, wind).slope / GetSeaVariance(SWaves{}, wind).slope, 1.0f, 0.02f);
}
} // namespace Tge::Water
