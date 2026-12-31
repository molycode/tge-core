#pragma once

#include <algorithm>
#include <string_view>

namespace Tge::Reflection
{
// Whether it names a file in a folder, and no path that leads elsewhere. No control character is in one: to a system that ends a name at its first zero,
// what stands before it is another name.
constexpr bool IsFileName(std::string_view const name)
{
	bool const hasForbidden{ std::ranges::any_of(name, [](char const character)
	                                             { return (static_cast<unsigned char>(character) < 0x20u) || (character == '/') || (character == '\\') || (character == ':'); }) };

	return !name.empty() && (name != ".") && (name != "..") && !hasForbidden;
}
} // namespace Tge::Reflection
