#include <tge/water/wave_motion.hpp>

#include <tge/assert.hpp>
#include <tge/water/clock.hpp>
#include <tge/water/shallows.hpp>

#include <cmath>

namespace Tge::Water
{
namespace
{
constexpr uint32_t NumMoments{ 3u };  // and as an index none of them
} // namespace

//////////////////////////////////////////////////////////////////////////
void CWaveMotion::Initialize(SWaves const& waves, Wind::SWind const& wind)
{
	for (SMoment& moment : m_moments)
	{
		moment.field.Initialize(waves, wind);
		moment.isSet = false;
	}

	MeasureCrest();
}

//////////////////////////////////////////////////////////////////////////
void CWaveMotion::Terminate()
{
	m_ahead.Wait();

	for (SMoment& moment : m_moments)
	{
		moment.field.Terminate();
		moment.isSet = false;
	}
}

//////////////////////////////////////////////////////////////////////////
void CWaveMotion::SetSea(SWaves const& waves, Wind::SWind const& wind)
{
	m_ahead.Wait();

	// Each at the time that it is of.
	for (SMoment& moment : m_moments)
	{
		moment.field.SetSea(waves, wind);
	}

	MeasureCrest();
}

//////////////////////////////////////////////////////////////////////////
void CWaveMotion::SetTime(double const seconds, float const stepSeconds)
{
	TGE_ASSERT(stepSeconds > 0.0f, "A step of the sea has to take some time");

	// By what the waves are made of and not by the time itself, whose last bits depend on how it was added up.
	double const   secondsBefore{ seconds - static_cast<double>(stepSeconds) };
	uint32_t const fractionBefore{ GetLoopFraction(secondsBefore) };
	uint32_t const fractionNow{ GetLoopFraction(seconds) };
	bool const     isDone{ m_moments[m_before].isSet && (m_moments[m_before].loopFraction == fractionBefore) && m_moments[m_now].isSet && (m_moments[m_now].loopFraction == fractionNow) };

	m_perSecond = 1.0f / stepSeconds;

	if (!isDone)
	{
		m_ahead.Wait();

		uint32_t now{ FindMoment(fractionNow) };
		uint32_t before{ FindMoment(fractionBefore) };

		if (before == NumMoments)
		{
			before = (now == 0u) ? 1u : 0u;
			MakeMoment(before, secondsBefore, fractionBefore);
		}

		if (now == NumMoments)
		{
			now = (before == 0u) ? 1u : 0u;
			MakeMoment(now, seconds, fractionNow);
		}

		m_before = before;
		m_now    = now;

		uint32_t const ahead{ NumMoments - before - now };
		double const   secondsAhead{ seconds + static_cast<double>(stepSeconds) };
		m_moments[ahead].isSet = false;
		m_ahead.SubmitJob([this, ahead, secondsAhead]() { MakeMoment(ahead, secondsAhead, GetLoopFraction(secondsAhead)); });
	}
}

//////////////////////////////////////////////////////////////////////////
SWaterMotion CWaveMotion::GetMotion(Math::Vec2 const& place, float const depth) const
{
	CWaveField const& now{ m_moments[m_now].field };
	SShoal const      shoal{ now.GetShoal(depth) };
	Math::Vec2 const  restingPlace{ now.FindRestingPlace(place, shoal) };
	Math::Vec3 const  shift{ now.GetDisplacement(restingPlace, shoal) };

	return SWaterMotion{ .height = shift.y, .velocity = m_perSecond * (shift - m_moments[m_before].field.GetDisplacement(restingPlace, shoal)) };
}

//////////////////////////////////////////////////////////////////////////
uint32_t CWaveMotion::FindMoment(uint32_t const loopFraction) const
{
	uint32_t moment{ 0u };

	while ((moment < NumMoments) && !(m_moments[moment].isSet && (m_moments[moment].loopFraction == loopFraction)))
	{
		++moment;
	}

	return moment;
}

//////////////////////////////////////////////////////////////////////////
void CWaveMotion::MakeMoment(uint32_t const moment, double const seconds, uint32_t const loopFraction)
{
	m_moments[moment].field.SetTime(seconds);
	m_moments[moment].loopFraction = loopFraction;
	m_moments[moment].isSet        = true;
}

//////////////////////////////////////////////////////////////////////////
void CWaveMotion::MeasureCrest()
{
	constexpr uint32_t NumPerSide{ 32u };
	constexpr float    Spacing{ 13.7f };             // m, no share of a patch's width
	constexpr double   HighestPerDeviation{ 6.0 };  // met once in more waves than a patch of the sea has

	// In the one that is for the next step, while no job is at it.
	SMoment& moment{ m_moments[NumMoments - m_before - m_now] };
	double   sum{ 0.0 };
	moment.isSet = false;
	moment.field.SetTime(0.0);

	for (uint32_t i{ 0u }; i < NumPerSide * NumPerSide; ++i)
	{
		double const height{ moment.field.GetHeight(Spacing * Math::Vec2{ static_cast<float>(i % NumPerSide), static_cast<float>(i / NumPerSide) }) };
		sum += height * height;
	}

	m_crest = static_cast<float>(HighestPerDeviation * std::sqrt(sum / (NumPerSide * NumPerSide)));
}
} // namespace Tge::Water
