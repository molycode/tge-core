#pragma once

#include <cstdint>

namespace Tge::Serialization
{
// What of a value is written.
enum class EScope : uint8_t
{
	Changes,    // what is not its default, as every file has it
	Everything  // the defaults too, for a person or a test to see them
};
} // namespace Tge::Serialization
