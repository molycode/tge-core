#include "direct_sea.hpp"

#include <gtest/gtest.h>

#include <tge/water/clock.hpp>
#include <tge/water/wave_field.hpp>
#include <tge/water/waves.hpp>
#include <tge/wind/wind.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace Tge::Water
{
namespace
{
constexpr double Seconds{ 37.3 };

// Spread over 3 km each way of the origin, on no grid of any band.
//////////////////////////////////////////////////////////////////////////
std::vector<Math::Vec2> GetPlaces(uint32_t const numPlaces)
{
	std::vector<Math::Vec2> places;

	for (uint32_t i = 0u; i < numPlaces; ++i)
	{
		places.emplace_back(std::fmod(static_cast<float>(i) * 617.03f, 6000.0f) - 3000.0f, std::fmod(static_cast<float>(i) * 1049.71f, 6000.0f) - 3000.0f);
	}

	return places;
}

// The mean square of how two seas differ, the second asked some way off.
//////////////////////////////////////////////////////////////////////////
double GetMeanSquare(CWaveField const& one, CWaveField const& other, Math::Vec2 const& offset)
{
	std::vector<Math::Vec2> const places{ GetPlaces(2000u) };
	double                        sum{ 0.0 };

	for (Math::Vec2 const& place : places)
	{
		double const difference{ one.GetHeight(place) - other.GetHeight(place + offset) };
		sum += difference * difference;
	}

	return sum / static_cast<double>(places.size());
}
} // namespace

// Negative control: a wave dropped from the pairs, or the grid read straight where it is held turned over.
//////////////////////////////////////////////////////////////////////////
TEST(WaveField, TheHeightIsTheSumOfItsWaves)
{
	SWaves const        waves{ .choppiness = 0.0f };
	Wind::SWind const   wind{ .heading = 0.6f, .speed = 8.0f };
	Testing::CDirectSea direct;
	CWaveField          field;

	direct.Initialize(waves, wind);
	field.Initialize(waves, wind);
	field.SetTime(Seconds);

	double worst{ 0.0 };

	for (Math::Vec2 const& place : GetPlaces(100u))
	{
		worst = std::max(worst, std::abs(field.GetHeight(place) - direct.GetDisplacement(place, Seconds).y));
	}

	RecordProperty("worst_metres", std::to_string(worst));
	EXPECT_LT(worst, 0.02);
}

// Negative control: no search, the height of the water that rests at the place.
//////////////////////////////////////////////////////////////////////////
TEST(WaveField, TheHeightIsTheWatersThatStandsThere)
{
	SWaves const        waves{ .choppiness = 1.0f };
	Wind::SWind const   wind{ .heading = 0.6f, .speed = 8.0f };
	Testing::CDirectSea direct;
	CWaveField          field;

	direct.Initialize(waves, wind);
	field.Initialize(waves, wind);
	field.SetTime(Seconds);

	double worst{ 0.0 };

	for (Math::Vec2 const& restingPlace : GetPlaces(100u))
	{
		Math::DVec3 const displacement{ direct.GetDisplacement(restingPlace, Seconds) };
		Math::Vec2 const  place{ restingPlace + Math::Vec2{ displacement.x, displacement.z } };
		worst = std::max(worst, std::abs(field.GetHeight(place) - displacement.y));
	}

	RecordProperty("worst_metres", std::to_string(worst));
	EXPECT_LT(worst, 0.03);
}

// Negative control: the sign of the time in a wave's phase.
//////////////////////////////////////////////////////////////////////////
TEST(WaveField, TheWavesRunWithTheWind)
{
	constexpr float WaySoFar{ 4.5f };  // m, of the highest waves in half a second

	Wind::SWind const wind{ .heading = 2.1f, .speed = 8.0f };
	Math::Vec2 const  way{ WaySoFar * Math::Vec2{ std::cos(wind.heading), std::sin(wind.heading) } };
	CWaveField        before;
	CWaveField        after;

	before.Initialize(SWaves{}, wind);
	after.Initialize(SWaves{}, wind);
	before.SetTime(Seconds);
	after.SetTime(Seconds + 0.5);

	EXPECT_LT(GetMeanSquare(before, after, way), 0.25 * GetMeanSquare(before, after, -way));
}

// The water at a place moves as it is seen to where it rests. Negative control: the place given back as it is.
//////////////////////////////////////////////////////////////////////////
TEST(WaveField, TheWaterAtAPlaceRestsWhereItsShiftBegins)
{
	constexpr float Depth{ 3.0f };

	CWaveField field;
	field.Initialize(SWaves{ .choppiness = 1.0f }, Wind::SWind{ .heading = 0.6f, .speed = 8.0f });
	field.SetTime(Seconds);

	for (Math::Vec2 const& restingPlace : GetPlaces(100u))
	{
		Math::Vec3 const displacement{ field.GetDisplacement(restingPlace, Depth) };
		Math::Vec2 const found{ field.FindRestingPlace(restingPlace + Math::Vec2{ displacement.x, displacement.z }, Depth) };

		EXPECT_NEAR(found.x, restingPlace.x, 0.02f);
		EXPECT_NEAR(found.y, restingPlace.y, 0.02f);
	}
}

// Negative control: the time wrapped after anything but the loop.
//////////////////////////////////////////////////////////////////////////
TEST(WaveField, TheSeaRepeatsAfterItsLoop)
{
	CWaveField first;
	CWaveField later;

	first.Initialize(SWaves{}, Wind::SWind{ .speed = 8.0f });
	later.Initialize(SWaves{}, Wind::SWind{ .speed = 8.0f });
	first.SetTime(Seconds);
	later.SetTime(Seconds + 1000.0 * LoopSeconds);

	EXPECT_LT(std::sqrt(GetMeanSquare(first, later, Math::Vec2{ 0.0f })), 1.0e-4);
}

// Negative control: patches sized by the wind, or random numbers that depend on it.
//////////////////////////////////////////////////////////////////////////
TEST(WaveField, ASmallChangeOfTheWindIsASmallChangeOfTheSea)
{
	CWaveField before;
	CWaveField after;
	CWaveField calm;

	before.Initialize(SWaves{}, Wind::SWind{ .heading = 0.6f, .speed = 8.0f });
	after.Initialize(SWaves{}, Wind::SWind{ .heading = 0.62f, .speed = 8.2f });
	calm.Initialize(SWaves{}, Wind::SWind{ .speed = 0.0f });

	for (CWaveField* const pField : { &before, &after, &calm })
	{
		pField->SetTime(Seconds);
	}

	EXPECT_LT(GetMeanSquare(before, after, Math::Vec2{ 0.0f }), 0.01 * GetMeanSquare(before, calm, Math::Vec2{ 0.0f }));
}

// Negative control: the spectrum asked at no wind, which divides by it.
//////////////////////////////////////////////////////////////////////////
TEST(WaveField, WithoutWindTheSeaIsFlat)
{
	CWaveField field;

	field.Initialize(SWaves{}, Wind::SWind{ .speed = 0.0f });
	field.SetTime(Seconds);

	EXPECT_EQ(field.GetHeight(Math::Vec2{ 12.5f, -3.0f }), 0.0f);
}
} // namespace Tge::Water
