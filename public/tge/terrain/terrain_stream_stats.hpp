#pragma once

#include <cstddef>
#include <cstdint>

namespace Tge::Terrain
{
struct STerrainStreamStats final
{
	size_t   numBytes{ 0u };        // of the samples that are there
	uint32_t numFamilies{ 0u };     // that are there and may go again
	uint32_t numEdited{ 0u };       // nodes that are other ground than the source's, and stay
	uint32_t numBeingRead{ 0u };    // families
	uint32_t numLeft{ 0u };         // that are wanted and not there
	uint64_t numReadEver{ 0u };
	uint32_t numUnreadable{ 0u };
};
} // namespace Tge::Terrain
