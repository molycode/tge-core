#pragma once

#include <cstdint>
#include <string_view>

namespace Tge::Json
{
// How a JSON text is set in lines.
struct SLayout final
{
	std::string_view indent{ "  " };
	uint32_t         indentColumns{ 2u };
	uint32_t         maxColumns{ 0u };   // a value stays on one line up to so many; at 0 an object is always split, and a list that holds one or another list
	bool             isSorted{ true };   // by key, not in the order the children stand in
};

// A line a key, which merges well.
inline constexpr SLayout SplitLayout{};

// As few lines as fit a screen's width, with the order the format states.
inline constexpr SLayout FittedLayout{ .indent = "\t", .indentColumns = 2u, .maxColumns = 120u, .isSorted = false };
} // namespace Tge::Json
