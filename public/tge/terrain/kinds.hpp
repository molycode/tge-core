#pragma once

#include <cstdint>
#include <vector>

namespace Tge::Terrain
{
struct STile;

constexpr uint32_t MaxKinds{ 32u };
constexpr uint32_t WholeShare{ 63u };
// What a quad's corners have between them at most, once LimitKinds has gone over them.
constexpr uint32_t MaxKindsPerQuad{ 3u };

// The kinds of ground at a sample, by their number: two, of which the second has so many of WholeShare parts.
struct SKinds final
{
	uint32_t first{ 0u };
	uint32_t second{ 0u };
	uint32_t share{ 0u };

	bool operator==(SKinds const&) const = default;
};

// As a tile has it: 5 bits, 5 bits, and the share in the upper 6. A sample of one kind has one form alone.
constexpr uint16_t PackKinds(SKinds const& kinds)
{
	bool const     isFirstAlone{ kinds.share == 0u || kinds.first == kinds.second };
	bool const     isSecondAlone{ !isFirstAlone && kinds.share >= WholeShare };
	uint32_t const first{ isSecondAlone ? kinds.second : kinds.first };
	uint32_t const second{ isFirstAlone ? kinds.first : kinds.second };

	return static_cast<uint16_t>(first | (second << 5u) | (((isFirstAlone || isSecondAlone) ? 0u : kinds.share) << 10u));
}

constexpr SKinds UnpackKinds(uint16_t const packed)
{
	return SKinds{ .first = packed & 31u, .second = (packed >> 5u) & 31u, .share = static_cast<uint32_t>(packed) >> 10u };
}

// Leaves no quad with more kinds at its corners than a pixel is blended of. What a quad has least of gives way, to what its sample has beside it or, where that is
// nothing, to the kind of the quad that most of the ground is. What is painted gives way only where no other kind of one or two neighbours makes room. A sample that tiles share
// stays the same in all of them, and a quad that is a hole may have more.
void LimitKinds(std::vector<STile>& tiles);
} // namespace Tge::Terrain
