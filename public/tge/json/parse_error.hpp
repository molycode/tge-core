#pragma once

#include <cstdint>
#include <string>

namespace Tge::Json
{
// Why a text is no JSON, and where, both counted from 1.
struct SParseError final
{
	uint32_t    line{ 1u };
	uint32_t    column{ 1u };  // in bytes
	std::string message{};
};
} // namespace Tge::Json
