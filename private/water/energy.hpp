#pragma once

namespace Tge::Water
{
struct SWaves;

// JONSWAP's energy over frequencies, in water of a depth (TMA).
struct SEnergy final
{
	double peak{ 0.0 };  // rad/s
	double scale{ 0.0 };
	double depthScale{ 0.0 };
};

SEnergy DescribeEnergy(double windSpeed, SWaves const& waves);

// How much of a wave's energy water leaves it: of its frequency times the root of the depth over gravity.
double GetDepthShare(double scaledFrequency);

double GetEnergy(SEnergy const& energy, double frequency);
} // namespace Tge::Water
