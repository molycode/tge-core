#include <tge/wind/clock.hpp>

#include <tge/wind/gusts.hpp>
#include <tge/wind/velocity.hpp>

#include <cmath>
#include <cstdint>

namespace Tge::Wind
{
namespace
{
//////////////////////////////////////////////////////////////////////////
float Repeat(double const metres)
{
	double const repeats{ metres / GustRepeat };

	return static_cast<float>((repeats - std::floor(repeats)) * GustRepeat);
}
} // namespace

//////////////////////////////////////////////////////////////////////////
void CWindClock::SetWind(SWind const& wind)
{
	m_wayBefore     = GetWay();
	m_changeSeconds = m_seconds;
	m_moment.wind   = wind;
}

//////////////////////////////////////////////////////////////////////////
void CWindClock::SetTime(double const seconds)
{
	m_seconds = seconds;
	Update();
}

//////////////////////////////////////////////////////////////////////////
void CWindClock::Restart()
{
	m_wayBefore     = Math::DVec3{ 0.0 };
	m_changeSeconds = 0.0;
	Update();
}

//////////////////////////////////////////////////////////////////////////
Math::DVec3 CWindClock::GetWay() const
{
	return m_wayBefore + Math::DVec3{ GetDirection(m_moment.wind), 1.0f } * (static_cast<double>(m_moment.wind.speed) * (m_seconds - m_changeSeconds));
}

//////////////////////////////////////////////////////////////////////////
void CWindClock::Update()
{
	Math::DVec3 const way{ GetWay() };

	for (uint32_t size = 0u; size < NumGustSizes; ++size)
	{
		m_moment.carried[size] = Math::Vec2{ Repeat(way.x * GustPaces[size]), Repeat(way.y * GustPaces[size]) };
	}

	m_moment.way = Repeat(way.z);
}
} // namespace Tge::Wind
