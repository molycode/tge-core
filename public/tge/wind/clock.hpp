#pragma once

#include <tge/math/types.hpp>
#include <tge/wind/moment.hpp>
#include <tge/wind/wind.hpp>

namespace Tge::Wind
{
// The wind through time. It carries its gusts by the way it has blown and not by speed times time, so one that changes moves
// none of them by a jump. Two clocks at one time agree where the wind has changed at the same times on both, or on neither
// since it was restarted.
class CWindClock final
{
public:

	CWindClock() = default;

	void SetWind(SWind const& wind);
	void SetTime(double seconds);

	// As though the wind had always blown as it does now.
	void Restart();

	double             GetTime() const { return m_seconds; }
	SWindMoment const& GetMoment() const { return m_moment; }

private:

	// x and y along (x, z), z whichever way it blew.
	Math::DVec3 GetWay() const;
	void        Update();

	Math::DVec3 m_wayBefore{ 0.0 };     // m, up to the last change of the wind
	double      m_changeSeconds{ 0.0 };
	double      m_seconds{ 0.0 };
	SWindMoment m_moment{};
};
} // namespace Tge::Wind
