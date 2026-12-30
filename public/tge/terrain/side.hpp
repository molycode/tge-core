#pragma once

#include <cstdint>

namespace Tge::Terrain
{
enum class ESide : uint32_t
{
	LeastX,
	MostX,
	LeastZ,
	MostZ,
};

constexpr uint32_t NumSides{ 4u };
} // namespace Tge::Terrain
