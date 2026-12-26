#pragma once

#include <tge/math/types.hpp>
#include <tge/water/waves.hpp>
#include <tge/wind/wind.hpp>

#include <vector>

namespace Tge::Water::Testing
{
// The sea summed wave by wave, each as 2 |h| cos(k.x - wt + its phase): slow, and nothing of the field's own ways.
class CDirectSea final
{
public:

	// The bands a CWaveField has.
	void Initialize(SWaves const& waves, Wind::SWind const& wind);

	Math::DVec3 GetDisplacement(Math::Vec2 const& restingPlace, double seconds) const;

private:

	struct SRunningWave final
	{
		Math::DVec2 waveVector{ 0.0 };
		Math::DVec2 amplitude{ 0.0 };
		double      frequency{ 0.0 };
	};

	std::vector<SRunningWave> m_waves;
	double                    m_choppiness{ 0.0 };
};
} // namespace Tge::Water::Testing
