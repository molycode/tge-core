#pragma once

#include <cstdint>

namespace Tge::Json
{
enum class EKind : uint8_t
{
	Null,
	Bool,
	Number,
	Text,
	List,
	Object
};
} // namespace Tge::Json
