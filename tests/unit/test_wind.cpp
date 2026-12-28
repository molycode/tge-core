#include <gtest/gtest.h>

#include <tge/math/functions.hpp>
#include <tge/math/types.hpp>
#include <tge/wind/clock.hpp>
#include <tge/wind/gusts.hpp>
#include <tge/wind/moment.hpp>
#include <tge/wind/velocity.hpp>
#include <tge/wind/wind.hpp>

#include <array>
#include <cmath>
#include <cstdint>

namespace Tge::Wind
{
namespace
{
constexpr SWind Breeze{ .heading = 0.6f, .speed = 8.0f, .gustiness = 0.2f };

//////////////////////////////////////////////////////////////////////////
SWindMoment GetMoment(SWind const& wind, double const seconds)
{
	CWindClock clock{};
	clock.SetWind(wind);
	clock.SetTime(seconds);

	return clock.GetMoment();
}

// A moment whose gusts lie so many metres on.
//////////////////////////////////////////////////////////////////////////
SWindMoment Carry(SWind const& wind, float const metres)
{
	SWindMoment moment{ .wind = wind };
	moment.carried.fill(GetDirection(wind) * metres);

	return moment;
}
} // namespace

// Negative control: a weight of the lattices halved.
//////////////////////////////////////////////////////////////////////////
TEST(Wind, ItBlowsAtItsSpeedOnAverageAndStraysByItsGustiness)
{
	constexpr uint32_t NumTimes{ 200'000u };

	Math::Vec2 const direction{ GetDirection(Breeze) };
	Math::DVec2      sum{ 0.0 };
	double           sumUp{ 0.0 };
	Math::DVec2      squares{ 0.0 };
	double           squaresUp{ 0.0 };
	CWindClock       clock{};

	clock.SetWind(Breeze);

	for (uint32_t i = 0u; i < NumTimes; ++i)
	{
		clock.SetTime(i * 0.73);

		Math::Vec3 const velocity{ GetVelocity(clock.GetMoment(), Math::Vec2{ 120.0f, -40.0f }) };
		double const     along{ velocity.x * direction.x + velocity.z * direction.y };
		double const     across{ velocity.z * direction.x - velocity.x * direction.y };

		sum       += Math::DVec2{ along, across };
		sumUp     += velocity.y;
		squares   += Math::DVec2{ along * along, across * across };
		squaresUp += velocity.y * velocity.y;
	}

	sum       /= NumTimes;
	sumUp     /= NumTimes;
	squares   /= NumTimes;
	squaresUp /= NumTimes;

	EXPECT_NEAR(sum.x / 8.0, 1.0, 0.01);
	EXPECT_NEAR(sum.y / 8.0, 0.0, 0.01);
	EXPECT_NEAR(sumUp / 8.0, 0.0, 0.01);
	EXPECT_NEAR(std::sqrt(squares.x - sum.x * sum.x) / 8.0, 0.2, 0.01);
	EXPECT_NEAR(std::sqrt(squares.y - sum.y * sum.y) / 8.0, 0.16, 0.01);
	EXPECT_NEAR(std::sqrt(squaresUp - sumUp * sumUp) / 8.0, 0.1, 0.01);
}

// Negative control: the gusts carried by the speed times the time.
//////////////////////////////////////////////////////////////////////////
TEST(Wind, AChangeMovesNoGustByAJump)
{
	CWindClock clock{};
	clock.SetWind(Breeze);
	clock.SetTime(5000.0);

	SWindMoment const before{ clock.GetMoment() };

	clock.SetWind(SWind{ .heading = 0.7f, .speed = 8.5f, .gustiness = 0.2f });
	clock.SetTime(5000.0);

	EXPECT_EQ(clock.GetMoment().carried, before.carried);
	EXPECT_EQ(clock.GetMoment().way, before.way);

	clock.SetTime(5000.01);

	EXPECT_NEAR(clock.GetMoment().way - before.way, 0.085f, 0.003f);

	for (uint32_t size = 0u; size < NumGustSizes; ++size)
	{
		EXPECT_LT(Math::Distance(clock.GetMoment().carried[size], before.carried[size]), 0.1f) << size;
	}
}

// Negative control: the steps summed as floats.
//////////////////////////////////////////////////////////////////////////
TEST(Wind, TwoClocksWithOneTimeHaveOneGust)
{
	CWindClock coarse{};
	CWindClock fine{};

	coarse.SetWind(Breeze);
	fine.SetWind(Breeze);

	for (uint32_t i = 1u; i <= 3600u * 60u; ++i)
	{
		fine.SetTime(i / 60.0);
	}

	coarse.SetTime(3600.0);

	EXPECT_EQ(coarse.GetMoment(), fine.GetMoment());
}

// Negative control: the restart keeps the way before it.
//////////////////////////////////////////////////////////////////////////
TEST(Wind, ARestartForgetsTheWindsBefore)
{
	CWindClock clock{};
	clock.SetWind(SWind{ .heading = 2.0f, .speed = 14.0f });
	clock.SetTime(33.0);
	clock.SetWind(Breeze);
	clock.SetTime(50.0);

	EXPECT_NE(clock.GetMoment(), GetMoment(Breeze, 50.0));

	clock.Restart();

	EXPECT_EQ(clock.GetMoment(), GetMoment(Breeze, 50.0));
}

// Negative control: the lattices' weights left out of the most.
//////////////////////////////////////////////////////////////////////////
TEST(Wind, NoGustIsFasterThanTheMost)
{
	SWind const       storm{ .heading = 0.3f, .speed = 20.0f, .gustiness = 0.4f };
	SWindMoment const moment{ .wind = storm };
	float             fastest{ 0.0f };

	for (uint32_t i = 0u; i < 400'000u; ++i)
	{
		fastest = Math::Max(fastest, Math::Length(GetVelocity(moment, Math::Vec2{ 1.37f * static_cast<float>(i % 1000u), 2.11f * static_cast<float>(i / 1000u) })));
	}

	EXPECT_LE(fastest, GetMaxSpeed(storm));
	EXPECT_GT(fastest, 0.6f * GetMaxSpeed(storm));
}

// Negative control: the paces of the sizes all 0.
//////////////////////////////////////////////////////////////////////////
TEST(Wind, AGustGoesWithTheWind)
{
	constexpr uint32_t NumPlaces{ 4000u };
	constexpr float    Metres{ 20.0f };

	Math::Vec2 const  way{ GetDirection(Breeze) * Metres };
	SWindMoment const now{ GetMoment(Breeze, 100.0) };
	SWindMoment const later{ GetMoment(Breeze, 100.0 + static_cast<double>(Metres / Breeze.speed)) };
	double            there{ 0.0 };
	double            here{ 0.0 };
	double            all{ 0.0 };

	for (uint32_t i = 0u; i < NumPlaces; ++i)
	{
		Math::Vec2 const place{ 17.3f * static_cast<float>(i), 31.7f * static_cast<float>(i % 200u) };
		double const     gust{ GetVelocity(now, place).y };

		there += gust * GetVelocity(later, place + way).y;
		here  += gust * GetVelocity(later, place).y;
		all   += gust * gust;
	}

	EXPECT_GT(there / all, 0.85);
	EXPECT_LT(here / all, 0.75);
}

// Negative control: the lattice's places not wrapped to its repeat.
//////////////////////////////////////////////////////////////////////////
TEST(Wind, ItHasNoSeam)
{
	constexpr float Step{ 0.01f };

	for (float const metres : { -0.005f, 63.995f, 16'383.995f })
	{
		Math::Vec3 const before{ GetVelocity(Carry(Breeze, metres), Math::Vec2{ 0.0f }) };
		Math::Vec3 const after{ GetVelocity(Carry(Breeze, metres + Step), Math::Vec2{ 0.0f }) };

		EXPECT_LT(Math::Distance(before, after), 0.02f) << metres;
	}

	SWindMoment const whole{ .wind = Breeze, .carried = { Math::Vec2{ 16'384.0f, 0.0f }, Math::Vec2{ 0.0f, 16'384.0f }, Math::Vec2{ -16'384.0f } } };

	EXPECT_LT(Math::Distance(GetVelocity(whole, Math::Vec2{ 5.0f, 9.0f }), GetVelocity(SWindMoment{ .wind = Breeze }, Math::Vec2{ 5.0f, 9.0f })), 1.0e-4f);
}

//////////////////////////////////////////////////////////////////////////
TEST(Wind, ACalmOneStandsStill)
{
	EXPECT_EQ(GetVelocity(GetMoment(SWind{ .speed = 0.0f }, 60.0), Math::Vec2{ 3.0f, 4.0f }), Math::Vec3{ 0.0f });
}
} // namespace Tge::Wind
