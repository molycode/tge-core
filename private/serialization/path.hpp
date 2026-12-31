#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace Tge::Serialization::Impl
{
// Where in a file a value is: a link for each object and list on the way, on the stack of the code that goes down it, so that a path costs
// nothing until there is an issue to name one.
struct SPath final
{
	SPath const*     pParent{ nullptr };
	std::string_view name{};         // of a field; empty for an entry of a list, and for the root
	size_t           index{ 0u };    // of an entry
};

std::string ToText(SPath const& path);
} // namespace Tge::Serialization::Impl
