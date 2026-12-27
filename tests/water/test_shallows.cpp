#include <gtest/gtest.h>

#include <tge/water/bands.hpp>
#include <tge/water/shallows.hpp>
#include <tge/water/spectrum.hpp>
#include <tge/water/wave_field.hpp>
#include <tge/water/waves.hpp>
#include <tge/wind/wind.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <vector>

namespace Tge::Water
{
namespace
{
constexpr std::array WindSpeeds{ 2.0f, 6.0f, 12.0f, 25.0f };

//////////////////////////////////////////////////////////////////////////
std::array<double, NumBands> GetVariances(SWaves const& waves, Wind::SWind const& wind)
{
	std::vector<SWave>           grid(256u * 256u);
	std::array<double, NumBands> variances{};

	for (uint32_t band = 0u; band < NumBands; ++band)
	{
		variances[band] = BuildBand(waves, wind, band, 256u, grid).height;
	}

	return variances;
}

// The waves' root mean square height, m.
//////////////////////////////////////////////////////////////////////////
double GetHeight(std::array<double, NumBands> const& atSea, SShoal const& shoal)
{
	double variance{ 0.0 };

	for (uint32_t band = 0u; band < NumBands; ++band)
	{
		variance += atSea[band] * shoal.shares[band] * shoal.shares[band];
	}

	return std::sqrt(8.0 * variance);
}
} // namespace

// The spectrum integrated in water of that depth, by a program apart from this code: test_spectrum.cpp's.
// Negative control: a band's energy taken by its longest wave alone.
//////////////////////////////////////////////////////////////////////////
TEST(Shallows, TheWavesAreAsHighAsTheirSpectrumInThatDepth)
{
	struct SReference final
	{
		float depth;
		float significantHeight;
	};

	constexpr std::array References{ SReference{ 10.0f, 2.6184f }, SReference{ 3.0f, 1.5036f } };

	SWaves const                       waves{ .fetch = 300'000.0f, .depth = 10'000.0f };
	Wind::SWind const                  wind{ .speed = 12.0f };
	SShallows const                    shallows{ DescribeShallows(waves, wind) };
	std::array<double, NumBands> const atSea{ GetVariances(waves, wind) };

	for (SReference const& reference : References)
	{
		double const height{ GetHeight(atSea, GetShoal(shallows, reference.depth - shallows.reach)) };

		EXPECT_NEAR(std::sqrt(2.0) * height / reference.significantHeight, 1.0, 0.05) << reference.depth;
	}
}

// Negative control: the limit left out.
//////////////////////////////////////////////////////////////////////////
TEST(Shallows, NoSeaIsHigherThanItsDepthLetsItStand)
{
	for (float const speed : WindSpeeds)
	{
		SWaves const                       waves{};
		Wind::SWind const                  wind{ .speed = speed };
		SShallows const                    shallows{ DescribeShallows(waves, wind) };
		std::array<double, NumBands> const atSea{ GetVariances(waves, wind) };

		// Between two steps the height goes evenly, over a limit that bends as a square does. A band's own waves are some percent off
		// their spectrum.
		constexpr double NumBetween{ SShallows::NumSteps - 1.0 };
		double const     chord{ 0.8 * 0.25 * (shallows.deepest + shallows.reach) / (NumBetween * NumBetween) };

		for (float over = 0.02f; over < 5.0f; over *= 1.3f)
		{
			EXPECT_LE(GetHeight(atSea, GetShoal(shallows, over - shallows.reach)), 0.82 * over + chord)
				<< std::format("{} m/s, {} m deep", speed, over);
		}
	}
}

// Negative control: the reach left out where a depth's step is found.
//////////////////////////////////////////////////////////////////////////
TEST(Shallows, TheWavesEndAtTheirReachAndAreWholeOutAtSea)
{
	for (float const speed : WindSpeeds)
	{
		SShallows const shallows{ DescribeShallows(SWaves{}, Wind::SWind{ .speed = speed }) };
		SShoal const    onLand{ GetShoal(shallows, -shallows.reach) };
		SShoal const    atSea{ GetShoal(shallows, shallows.deepest) };

		EXPECT_GT(shallows.reach, 0.0f);
		EXPECT_EQ(onLand.shares, (std::array{ 0.0f, 0.0f, 0.0f, 0.0f })) << speed;
		EXPECT_GT(std::ranges::min(GetShoal(shallows, 0.0f).shares), 0.05f) << speed;
		EXPECT_GE(std::ranges::min(atSea.shares), 0.99f) << speed;
	}
}

// Negative control: the share worked out of what the depth has left of the waves.
//////////////////////////////////////////////////////////////////////////
TEST(Shallows, TheWavesBreakBeforeTheWatersEdgeAndNotOutAtSea)
{
	for (float const speed : WindSpeeds)
	{
		SShallows const shallows{ DescribeShallows(SWaves{}, Wind::SWind{ .speed = speed }) };

		EXPECT_GT(GetShoal(shallows, 0.0f).broken, 0.9f) << speed;
		EXPECT_LE(GetShoal(shallows, shallows.deepest).broken, 0.01f) << speed;
	}
}

// Negative control: a step's waves taken from the steps in turn.
//////////////////////////////////////////////////////////////////////////
TEST(Shallows, ItOnlyGetsCalmerTowardTheBeach)
{
	for (float const speed : WindSpeeds)
	{
		SShallows const shallows{ DescribeShallows(SWaves{}, Wind::SWind{ .speed = speed }) };

		for (uint32_t i = 1u; i < SShallows::NumSteps; ++i)
		{
			for (uint32_t band = 0u; band < NumBands; ++band)
			{
				EXPECT_GE(shallows.steps[i].shares[band], shallows.steps[i - 1u].shares[band]) << std::format("{} m/s, step {}, band {}", speed, i, band);
			}

			EXPECT_LE(shallows.steps[i].broken, shallows.steps[i - 1u].broken + 1.0e-6f) << std::format("{} m/s, step {}", speed, i);
		}
	}
}

// Negative control: the depth left out of the height.
//////////////////////////////////////////////////////////////////////////
TEST(Shallows, TheHeightAtAPlaceFollowsItsDepth)
{
	SWaves const      waves{ .choppiness = 0.0f };
	Wind::SWind const wind{ .heading = 0.6f, .speed = 10.0f };
	SShallows const   shallows{ DescribeShallows(waves, wind) };
	CWaveField        field;

	field.Initialize(waves, wind);
	field.SetTime(37.3);

	double atSea{ 0.0 };
	double byTheBeach{ 0.0 };

	for (uint32_t i = 0u; i < 1000u; ++i)
	{
		Math::Vec2 const place{ std::fmod(static_cast<float>(i) * 617.03f, 6000.0f), std::fmod(static_cast<float>(i) * 1049.71f, 6000.0f) };

		EXPECT_EQ(field.GetHeight(place, -shallows.reach), 0.0f);
		EXPECT_EQ(field.GetHeight(place, 1.0e6f), field.GetHeight(place));

		atSea      += field.GetHeight(place) * field.GetHeight(place);
		byTheBeach += field.GetHeight(place, 1.0f) * field.GetHeight(place, 1.0f);
	}

	// The shortest band is no part of the field.
	std::array<double, NumBands> const variances{ GetVariances(waves, wind) };
	SShoal const                       shoal{ GetShoal(shallows, 1.0f) };
	double                             whole{ 0.0 };
	double                             left{ 0.0 };

	for (uint32_t band = 0u; band < 3u; ++band)
	{
		whole += variances[band];
		left  += variances[band] * shoal.shares[band] * shoal.shares[band];
	}

	EXPECT_NEAR(std::sqrt(byTheBeach / atSea) / std::sqrt(left / whole), 1.0, 0.1);

	field.Terminate();
}
} // namespace Tge::Water
