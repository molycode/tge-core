#pragma once

#include <tge/math/types.hpp>
#include <tge/terrain/terrain_data.hpp>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace Tge::Terrain
{
// m over m from the origin.
using TGround = std::function<double(double, double)>;

struct STilePlace final
{
	Math::IVec2 place{ 0 };
	uint32_t    level{ 0u };
};

constexpr float Spacing{ 0.5f };
constexpr float HeightOffset{ -40.0f };
constexpr float HeightStep{ 0.002f };

// Hills of 63 and 50 m, 12 m to either side: the steepest climb at some 60 degrees.
double GetHills(double x, double z);

// 0.3 m a metre along x and falling 0.1 along z.
double GetRamp(double x, double z);

STile MakeTile(TGround const& ground, STilePlace const& where);

STerrainData MakeTerrain(TGround const& ground, std::span<STilePlace const> places);

// Four tiles of level 0, 0.5 m between samples, with eight of level 1 round them: from -128 to 256 m each way.
std::vector<STilePlace> GetTwoSizes();
} // namespace Tge::Terrain
