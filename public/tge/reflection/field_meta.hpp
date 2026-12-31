#pragma once

#include <tge/reflection/stated.hpp>

#include <limits>
#include <string_view>

namespace Tge::Reflection
{
// What a field says besides its name and its member. The range is what a value has to keep to, component by component, and no slider's.
struct SFieldMeta final
{
	std::string_view unit{};
	double           min{ -std::numeric_limits<double>::infinity() };
	double           max{ std::numeric_limits<double>::infinity() };
	bool             isMinOutside{ false };  // the range is open there
	bool             isMaxOutside{ false };
	bool             isInfiniteTaken{ false };  // infinity is a value of it, which a file states as null
	bool             isColor{ false };          // linear red, green and blue, and an alpha where there are four
	bool             isFileName{ false };       // of a text: one in a folder its reader knows, and never a path that leads elsewhere
	bool             isPlaceCounted{ false };   // of a list whose entries are known by their number: one that cannot be read leaves the list none
	bool             isSaved{ true };
	EStated          stated{ EStated::WhereChanged };
	std::string_view formerly{};  // a name it had, still read and no longer written
	std::string_view asset{};     // what kind of file it names: "model", "effect"
	std::string_view note{};      // for a person, where the name does not say it
};
} // namespace Tge::Reflection
