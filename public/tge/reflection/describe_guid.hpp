#pragma once

#include <tge/reflection/description.hpp>

#include <tge/guid.hpp>

#include <string>
#include <string_view>

namespace Tge::Reflection
{
template <typename TTag>
struct SDescription<SGuid<TTag>> final
{
	static constexpr std::string_view name{ "guid" };

	static std::string ToText(SGuid<TTag> const& guid) { return ToString(guid); }
	static bool        FromText(std::string_view const text, SGuid<TTag>& outGuid) { return FromString(text, outGuid); }
};
} // namespace Tge::Reflection
