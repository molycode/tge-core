#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace Tge::Model
{
// Where an image's levels finer than its first resident one are read from, by whatever read the image. Any thread's.
class ITextureLevelSource
{
public:

	virtual ~ITextureLevelSource() = default;

	// The levels [first, first + numLevels) as the texture stores them, finest first. None where one cannot be read, or
	// where the file was written since the image was.
	[[nodiscard]] virtual std::optional<std::vector<std::vector<uint8_t>>> ReadLevels(uint32_t first, uint32_t numLevels) const = 0;
};
} // namespace Tge::Model
