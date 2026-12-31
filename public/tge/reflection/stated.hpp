#pragma once

#include <cstdint>

namespace Tge::Reflection
{
// When a field is written, and what becomes of an object that does not state it.
enum class EStated : uint8_t
{
	WhereChanged,  // only where it is not its default
	Always,        // its default too, and an object that does not state it is warned of
	Required       // likewise, and an object without it, or with a value of it that cannot be read, is none
};
} // namespace Tge::Reflection
