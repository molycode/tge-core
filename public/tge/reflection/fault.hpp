#pragma once

#include <string>

namespace Tge::Reflection
{
// What is wrong with a value, and where in it.
struct SFault final
{
	std::string path{};     // as in inside[1].other.albedo; empty for the value itself
	std::string message{};  // the end of a sentence: "is over 1"
};
} // namespace Tge::Reflection
