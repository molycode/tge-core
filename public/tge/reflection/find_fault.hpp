#pragma once

#include <tge/reflection/fault.hpp>
#include <tge/reflection/get_type_info.hpp>
#include <tge/reflection/type_info.hpp>

#include <optional>

namespace Tge::Reflection
{
// What keeps the value from the range its field states. A number that is not finite is in no range but that of a field which takes infinity. An
// optional is judged by what it holds, a row and a list by each of their numbers, and an object by none: its own fields state theirs.
std::optional<SFault> FindRangeFault(SFieldInfo const& field, void const* pValue);

// The first thing wrong with a value and all it holds: by the ranges its fields state, and by the rules of its types.
std::optional<SFault> FindFault(STypeInfo const& type, void const* pValue);

//////////////////////////////////////////////////////////////////////////
template <typename T>
std::optional<SFault> FindFault(T const& value)
{
	return FindFault(GetTypeInfo<T>(), &value);
}

//////////////////////////////////////////////////////////////////////////
template <typename T>
bool IsValid(T const& value)
{
	return !FindFault(value).has_value();
}
} // namespace Tge::Reflection
