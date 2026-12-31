#pragma once

#include <tge/reflection/field_info.hpp>

#include <string_view>

namespace Tge::Reflection
{
//////////////////////////////////////////////////////////////////////////
// Whether two fields of a type can stand in one file. A name is a value or a block with values in it, and a former one may be a block's now: a number that became one.
constexpr bool AreNamesApart(SFieldInfo const& left, SFieldInfo const& right)
{
	auto const isBlockOf{ [](std::string_view const block, std::string_view const name)
		                  { return name.starts_with(block) && name.substr(block.size()).starts_with('.'); } };
	auto const isFormerOf{ [](std::string_view const former, SFieldInfo const& other)
		                   { return !former.empty() && ((former == other.name) || (former == other.meta.formerly)); } };

	return (left.name != right.name) && !isBlockOf(left.name, right.name) && !isBlockOf(right.name, left.name) && !isFormerOf(left.meta.formerly, right)
	    && !isFormerOf(right.meta.formerly, left);
}
} // namespace Tge::Reflection
