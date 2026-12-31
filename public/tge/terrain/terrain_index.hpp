#pragma once

#include <tge/math/types.hpp>
#include <cstdint>
#include <vector>

namespace Tge::Terrain
{
// What is known of a ground before any of its samples is there: SNode's of the same names.
struct STerrainIndex final
{
	struct SEntry final
	{
		Math::IVec2 place{ 0 };
		uint32_t    level{ 0u };
		bool        isLeaf{ false };
		uint16_t    lowest{ 0u };
		uint16_t    highest{ 0u };
		float       error{ 0.0f };

		bool operator==(SEntry const&) const = default;
	};

	// STerrainData's.
	float spacing{ 1.0f };
	float heightOffset{ 0.0f };
	float heightStep{ 0.01f };

	std::vector<SEntry>   nodes;     // in the order of CHeightField::GetNodes
	std::vector<uint64_t> contents;  // of each: the same number is the same ground, in whichever file; or empty, where nobody knows

	bool operator==(STerrainIndex const&) const = default;
};
} // namespace Tge::Terrain
