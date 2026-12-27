#include "energy.hpp"

#include "dispersion.hpp"
#include <tge/water/waves.hpp>

#include <cmath>

// The formulas and their sources: docs/water.md.
namespace Tge::Water
{
//////////////////////////////////////////////////////////////////////////
SEnergy DescribeEnergy(double const windSpeed, SWaves const& waves)
{
	return SEnergy{ .peak       = 22.0 * std::cbrt(Gravity * Gravity / (windSpeed * waves.fetch)),
		            .scale      = 0.076 * std::pow(windSpeed * windSpeed / (waves.fetch * Gravity), 0.22) * Gravity * Gravity,
		            .depthScale = std::sqrt(waves.depth / Gravity) };
}

//////////////////////////////////////////////////////////////////////////
double GetDepthShare(double const scaledFrequency)
{
	double share{ 1.0 };

	if (scaledFrequency <= 1.0)
	{
		share = 0.5 * scaledFrequency * scaledFrequency;
	}
	else if (scaledFrequency < 2.0)
	{
		share = 1.0 - 0.5 * (2.0 - scaledFrequency) * (2.0 - scaledFrequency);
	}

	return share;
}

//////////////////////////////////////////////////////////////////////////
double GetEnergy(SEnergy const& energy, double const frequency)
{
	double const width{ ((frequency <= energy.peak) ? 0.07 : 0.09) * energy.peak };
	double const offset{ (frequency - energy.peak) / width };
	double const enhancement{ std::pow(3.3, std::exp(-0.5 * offset * offset)) };
	double const falloff{ std::exp(-1.25 * std::pow(energy.peak / frequency, 4.0)) };

	return energy.scale / std::pow(frequency, 5.0) * falloff * enhancement * GetDepthShare(frequency * energy.depthScale);
}
} // namespace Tge::Water
