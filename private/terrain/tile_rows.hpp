#pragma once

#include <tge/math/types.hpp>
#include <cstdint>

namespace Tge::Terrain
{
struct STile;

// Rows of a tile's quads, along x: none where they end no later than they begin.
struct STileRows final
{
	uint32_t first{ 0u };
	uint32_t end{ 0u };

	bool HasAny() const { return first < end; }
};

STileRows JoinRows(STileRows const& one, STileRows const& other);

// Those that have another corner or another hole in one of two tiles at the same place.
STileRows FindOtherRows(STile const& before, STile const& after);

// Those with another corner within a square of the quads, counted from its first.
STileRows FindOtherRows(STile const& before, STile const& after, Math::UVec2 const& first, uint32_t numQuads);
} // namespace Tge::Terrain
