#pragma once

namespace Tge::Water
{
inline constexpr double Gravity{ 9.81 };  // m/s^2

// A wave by its length: how fast it turns, and how fast its energy travels.
struct SDispersion final
{
	double frequency{ 0.0 };   // rad/s
	double groupSpeed{ 0.0 };  // m/s
};

// Both in SI units, the wave number in rad/m.
SDispersion Disperse(double waveNumber, double depth);
} // namespace Tge::Water
