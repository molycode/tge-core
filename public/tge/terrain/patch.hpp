#pragma once

#include <cstdint>

namespace Tge::Terrain
{
// What a node has of QuadsPerPatch quads a side.
struct SPatch final
{
	uint16_t lowest{ 0u };    // of the corners of the quads that are there
	uint16_t highest{ 0u };
	bool     hasHoles{ false };
	bool     isEmpty{ true };
	uint32_t kinds{ 1u };     // of ground, a bit each, of its samples and of all finer ones under it
};
} // namespace Tge::Terrain
