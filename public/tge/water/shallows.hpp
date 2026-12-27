#pragma once

#include <tge/water/bands.hpp>
#include <array>
#include <cstdint>

namespace Tge
{
namespace Wind
{
struct SWind;
} // namespace Wind

namespace Water
{
struct SWaves;

// What a depth of water leaves of a sea's waves.
struct SShoal final
{
	std::array<float, NumBands> shares{};     // of each band's height out at sea
	float                       broken{ 0.0f };  // of its waves, the share that breaks for want of depth

	bool operator==(SShoal const&) const = default;
};

// A sea's waves by the depth of the water under them, down to where they end on the beach.
struct SShallows final
{
	static constexpr uint32_t NumSteps{ 64u };

	std::array<SShoal, NumSteps> steps{};          // closer together the shallower it is: FindStep
	float                        reach{ 0.0f };    // m above the sea's level, past which no wave comes
	float                        deepest{ 0.0f };  // m, from where on the waves are those out at sea

	bool operator==(SShallows const&) const = default;
};

SShallows DescribeShallows(SWaves const& waves, Wind::SWind const& wind);

// Where a depth lies among the steps, from 0 to the last one. Ground that is dry at rest has a depth below 0.
float  FindStep(SShallows const& shallows, float depth);
SShoal GetShoal(SShallows const& shallows, float depth);
} // namespace Water
} // namespace Tge
