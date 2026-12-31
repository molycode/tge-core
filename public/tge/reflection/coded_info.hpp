#pragma once

#include <string>
#include <string_view>

namespace Tge::Reflection
{
struct SCodedInfo final
{
	std::string (*toText)(void const* pValue){ nullptr };
	bool        (*fromText)(std::string_view text, void* pValue){ nullptr };  // false leaves the value as it was
	bool        (*areEqual)(void const* pLeft, void const* pRight){ nullptr };
	void        (*assign)(void* pTo, void const* pFrom){ nullptr };
};
} // namespace Tge::Reflection
