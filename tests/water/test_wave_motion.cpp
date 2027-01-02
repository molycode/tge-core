#include <gtest/gtest.h>

#include <tge/threading/job_system.hpp>
#include <tge/water/wave_field.hpp>
#include <tge/water/wave_motion.hpp>
#include <tge/water/waves.hpp>
#include <tge/wind/wind.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace Tge::Water
{
namespace
{
constexpr float StepSeconds{ 1.0f / 60.0f };
constexpr float Deep{ 1.0e4f };  // m

Wind::SWind const Breeze{ .heading = 0.6f, .speed = 8.0f };

//////////////////////////////////////////////////////////////////////////
Math::Vec2 GetPlace(uint32_t const i)
{
	return Math::Vec2{ std::fmod(static_cast<float>(i) * 617.03f, 600.0f) - 300.0f, std::fmod(static_cast<float>(i) * 149.71f, 600.0f) - 300.0f };
}

// Of what two fields say of the same moments, to the bit.
//////////////////////////////////////////////////////////////////////////
void ExpectTheSame(CWaveMotion const& motion, CWaveField& now, CWaveField& before, double const seconds)
{
	now.SetTime(seconds);
	before.SetTime(seconds - static_cast<double>(StepSeconds));

	for (uint32_t i = 0u; i < 50u; ++i)
	{
		float const        depth{ (i % 2u == 0u) ? Deep : 1.5f };
		Math::Vec2 const   place{ GetPlace(i) };
		Math::Vec2 const   restingPlace{ now.FindRestingPlace(place, depth) };
		Math::Vec3 const   shift{ now.GetDisplacement(restingPlace, depth) };
		Math::Vec3 const   velocity{ (1.0f / StepSeconds) * (shift - before.GetDisplacement(restingPlace, depth)) };
		SWaterMotion const found{ motion.GetMotion(place, depth) };

		ASSERT_EQ(found.height, shift.y) << "at " << seconds;
		ASSERT_EQ(found.velocity.x, velocity.x) << "at " << seconds;
		ASSERT_EQ(found.velocity.y, velocity.y) << "at " << seconds;
		ASSERT_EQ(found.velocity.z, velocity.z) << "at " << seconds;
	}
}
} // namespace

// Step by step, twice at once, and after leaps ahead, back, by one step and by none.
// Negative control: make the moment ahead for another time than it is kept by, or write it over the one before.
//////////////////////////////////////////////////////////////////////////
TEST(WaveMotion, AnswersAsTwoFieldsDoWhateverTimesItIsAskedFor)
{
	CWaveMotion motion;
	CWaveField  now;
	CWaveField  before;
	motion.Initialize(SWaves{}, Breeze);
	now.Initialize(SWaves{}, Breeze);
	before.Initialize(SWaves{}, Breeze);

	double                       seconds{ 37.3 };
	std::array<double, 11> const steps{ 0.0, 1.0, 1.0, 0.0, 1.0, -1.0, 1.0, 1.0, 400.0, 1.0, -403.0 };

	for (double const step : steps)
	{
		seconds += step * static_cast<double>(StepSeconds);
		motion.SetTime(seconds, StepSeconds);
		ExpectTheSame(motion, now, before, seconds);
	}

	motion.Terminate();
}

// Negative control: give one of the moments no other sea.
//////////////////////////////////////////////////////////////////////////
TEST(WaveMotion, AnotherSeaLeavesNothingOfTheLastOne)
{
	SWaves const other{ .fetch = 5'000.0f, .seed = 3u };
	CWaveMotion  motion;
	CWaveField   now;
	CWaveField   before;
	motion.Initialize(SWaves{}, Breeze);
	motion.SetTime(10.0, StepSeconds);
	motion.SetSea(other, Breeze);
	motion.SetTime(10.0, StepSeconds);
	now.Initialize(other, Breeze);
	before.Initialize(other, Breeze);
	ExpectTheSame(motion, now, before, 10.0);
	motion.Terminate();
}

// Negative control: once the root of the mean square and not six times, or a crest that SetSea leaves as it was.
//////////////////////////////////////////////////////////////////////////
TEST(WaveMotion, NoWaveIsHigherThanTheCrestAndTheSeaIsNotFarBelowIt)
{
	CWaveMotion motion;
	motion.Initialize(SWaves{}, Wind::SWind{ .heading = 0.6f, .speed = 0.0f });
	EXPECT_EQ(motion.GetCrest(), 0.0f);

	for (float const speed : { 4.0f, 8.0f, 14.0f })
	{
		float highest{ 0.0f };
		motion.SetSea(SWaves{}, Wind::SWind{ .heading = 0.6f, .speed = speed });

		for (double const seconds : { 3.0, 71.5, 900.25 })
		{
			motion.SetTime(seconds, StepSeconds);

			for (uint32_t i{ 0u }; i < 2000u; ++i)
			{
				highest = std::max(highest, motion.GetMotion(GetPlace(i), Deep).height);
			}
		}

		EXPECT_LT(highest, motion.GetCrest()) << speed;
		EXPECT_GT(highest, 0.3f * motion.GetCrest()) << speed;
	}

	motion.Terminate();
}
} // namespace Tge::Water
