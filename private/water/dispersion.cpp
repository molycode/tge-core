#include "dispersion.hpp"

#include <algorithm>
#include <cmath>

// The formulas and their sources: docs/water.md.
namespace Tge::Water
{
namespace
{
constexpr double SurfaceTension{ 0.074 / 1000.0 };  // N/m over water's density
} // namespace

//////////////////////////////////////////////////////////////////////////
SDispersion Disperse(double const waveNumber, double const depth)
{
	double const squared{ waveNumber * waveNumber };
	double const restoring{ waveNumber * (Gravity + SurfaceTension * squared) };
	double const depthTanh{ std::tanh(waveNumber * depth) };
	double const depthSech{ 1.0 / std::cosh(std::min(waveNumber * depth, 700.0)) };  // deeper it is 0 all the same, by way of an overflow at which a program that traps them would stop
	double const frequency{ std::sqrt(restoring * depthTanh) };
	double const slope{ (Gravity + 3.0 * SurfaceTension * squared) * depthTanh + depth * restoring * depthSech * depthSech };

	return SDispersion{ .frequency = frequency, .groupSpeed = slope / (2.0 * frequency) };
}
} // namespace Tge::Water
