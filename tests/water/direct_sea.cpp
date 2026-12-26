#include "direct_sea.hpp"

#include <tge/math/constants.hpp>
#include <tge/water/bands.hpp>
#include <tge/water/clock.hpp>
#include <tge/water/spectrum.hpp>

#include <cmath>

namespace Tge::Water::Testing
{
//////////////////////////////////////////////////////////////////////////
void CDirectSea::Initialize(SWaves const& waves, Wind::SWind const& wind)
{
	constexpr uint32_t Resolution{ 128u };

	std::vector<SWave> grid(Resolution * Resolution);
	m_choppiness = waves.choppiness;

	for (uint32_t band = 0u; band < 3u; ++band)
	{
		BuildBand(waves, wind, band, Resolution, grid);

		for (uint32_t i = 0u; i < grid.size(); ++i)
		{
			if (grid[i].numTurns != 0u)
			{
				double const x{ i % Resolution - ((i % Resolution < 64u) ? 0.0 : 128.0) };
				double const z{ i / Resolution - ((i / Resolution < 64u) ? 0.0 : 128.0) };

				m_waves.push_back(SRunningWave{ .waveVector = Math::DVec2{ x, z } * (Math::SConstants<double>::TwoPi / BandSizes[band]),
					                            .amplitude  = { grid[i].real, grid[i].imaginary },
					                            .frequency  = grid[i].numTurns * Math::SConstants<double>::TwoPi / LoopSeconds });
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////////
Math::DVec3 CDirectSea::GetDisplacement(Math::Vec2 const& restingPlace, double const seconds) const
{
	Math::DVec3 sum{ 0.0 };

	for (SRunningWave const& wave : m_waves)
	{
		double const      phase{ wave.waveVector.x * restingPlace.x + wave.waveVector.y * restingPlace.y - wave.frequency * seconds };
		double const      height{ 2.0 * (wave.amplitude.x * std::cos(phase) - wave.amplitude.y * std::sin(phase)) };
		double const      quarterBehind{ 2.0 * (wave.amplitude.x * std::sin(phase) + wave.amplitude.y * std::cos(phase)) };
		Math::DVec2 const shift{ wave.waveVector * (-m_choppiness * quarterBehind / std::hypot(wave.waveVector.x, wave.waveVector.y)) };

		sum += Math::DVec3{ shift.x, height, shift.y };
	}

	return sum;
}
} // namespace Tge::Water::Testing
