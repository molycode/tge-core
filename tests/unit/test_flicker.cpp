#include <gtest/gtest.h>

#include <tge/light/flicker.hpp>
#include <tge/light/flicker_moment.hpp>
#include <tge/light/flickering.hpp>
#include <tge/math/functions.hpp>
#include <tge/math/types.hpp>

#include <cmath>
#include <cstdint>

namespace Tge::Light
{
namespace
{
constexpr SFlicker Flame{ .amount = 0.6f, .rate = 6.0f, .sway = 0.05f };
constexpr uint32_t Seed{ 7u };
constexpr uint32_t NumTimes{ 200'000u };
constexpr double   Step{ 0.0731 };  // s
} // namespace

// Negative control: a corner from 0 to 1.
//////////////////////////////////////////////////////////////////////////
TEST(Flicker, ItsMeanIsTheLightsOwn)
{
	double      intensity{ 0.0 };
	Math::DVec3 offset{ 0.0 };

	for (uint32_t i{ 0u }; i < NumTimes; ++i)
	{
		SFlickerMoment const moment{ GetFlickerMoment(Flame, Seed, i * Step) };
		intensity += moment.intensity;
		offset += Math::DVec3{ moment.offset };
	}

	EXPECT_NEAR(intensity / NumTimes, 1.0, 0.005);
	EXPECT_LT(Math::Length(Math::Vec3{ offset / static_cast<double>(NumTimes) }), 0.02f * Flame.sway);
}

// Negative control: the weights not one in sum.
//////////////////////////////////////////////////////////////////////////
TEST(Flicker, ItStraysNoFurtherThanItIsTold)
{
	float least{ 1.0f };
	float most{ 1.0f };
	float furthest{ 0.0f };

	for (uint32_t i{ 0u }; i < NumTimes; ++i)
	{
		SFlickerMoment const moment{ GetFlickerMoment(Flame, Seed, i * Step) };
		least    = Math::Min(least, moment.intensity);
		most     = Math::Max(most, moment.intensity);
		furthest = Math::Max(furthest, Math::Max(std::abs(moment.offset.x), Math::Max(std::abs(moment.offset.y), std::abs(moment.offset.z))));
	}

	EXPECT_GE(least, 1.0f - Flame.amount);
	EXPECT_LE(most, 1.0f + Flame.amount);
	EXPECT_LE(furthest, Flame.sway);
	// And makes use of it.
	EXPECT_LT(least, 1.0f - (0.7f * Flame.amount));
	EXPECT_GT(most, 1.0f + (0.7f * Flame.amount));
}

// Negative control: the cell's share left out of the mix.
//////////////////////////////////////////////////////////////////////////
TEST(Flicker, ItNeverJumps)
{
	constexpr double Short{ 1.0 / 2000.0 };  // s
	float            most{ 0.0f };
	float            before{ GetFlickerMoment(Flame, Seed, 0.0).intensity };

	for (uint32_t i{ 1u }; i < NumTimes; ++i)
	{
		float const now{ GetFlickerMoment(Flame, Seed, i * Short).intensity };
		most   = Math::Max(most, std::abs(now - before));
		before = now;
	}

	// The quintic is steepest by 1.875 a cell, and a cell is crossed from -1 to 1 at most.
	EXPECT_LT(most, 2.0f * 1.875f * Flame.amount * Flame.rate * static_cast<float>(Short));
}

// Negative control: the rate left out of what is steady, and the light stands at whatever its seed gives it.
//////////////////////////////////////////////////////////////////////////
TEST(Flicker, AtNoRateItIsSteady)
{
	SFlicker still{ Flame };
	still.rate = 0.0f;

	EXPECT_TRUE(IsSteady(still));
	EXPECT_EQ(GetFlickerMoment(still, Seed, 12.3), SFlickerMoment{});
}

// Negative control: the seed left out of the stream.
//////////////////////////////////////////////////////////////////////////
TEST(Flicker, TwoSeedsFlickerEachOnItsOwn)
{
	double together{ 0.0 };
	double alone{ 0.0 };

	for (uint32_t i{ 0u }; i < NumTimes; ++i)
	{
		double const one{ GetFlickerMoment(Flame, Seed, i * Step).intensity - 1.0 };
		double const other{ GetFlickerMoment(Flame, Seed + 1u, i * Step).intensity - 1.0 };
		together += one * other;
		alone    += one * one;
	}

	EXPECT_LT(std::abs(together), 0.03 * alone);
}

// Negative control: the time taken as a float.
//////////////////////////////////////////////////////////////////////////
TEST(Flicker, ItIsAsSmoothAfterAMonth)
{
	constexpr double Month{ 30.0 * 86400.0 };
	constexpr double Frame{ 1.0 / 240.0 };
	uint32_t         numStill{ 0u };

	for (uint32_t i{ 0u }; i < 2000u; ++i)
	{
		numStill += (GetFlickerMoment(Flame, Seed, Month + (i * Frame)) == GetFlickerMoment(Flame, Seed, Month + ((i + 1u) * Frame))) ? 1u : 0u;
	}

	EXPECT_EQ(numStill, 0u);
}
} // namespace Tge::Light
