#pragma once

#include <tge/reflection/get_type_info.hpp>
#include <tge/reflection/type_info.hpp>

namespace Tge::Reflection
{
// An override is a type that holds some of another type's fields as optionals, under the same names: what it states stands in for what the other
// says. What else it holds, whom it overrides and where that stands, is no field of the other's and left alone.

// States each field that differs between the value and what it was made from; false where none does.
bool StateDifferences(STypeInfo const& overrideType, void* pOverride, STypeInfo const& type, void const* pValue, void const* pBase);

// Puts what is stated in the value's place.
void ApplyStated(STypeInfo const& overrideType, void const* pOverride, STypeInfo const& type, void* pValue);

//////////////////////////////////////////////////////////////////////////
template <typename TOverride, typename T>
bool StateDifferences(TOverride& override, T const& value, T const& base)
{
	return StateDifferences(GetTypeInfo<TOverride>(), &override, GetTypeInfo<T>(), &value, &base);
}

//////////////////////////////////////////////////////////////////////////
template <typename TOverride, typename T>
void ApplyStated(TOverride const& override, T& value)
{
	ApplyStated(GetTypeInfo<TOverride>(), &override, GetTypeInfo<T>(), &value);
}
} // namespace Tge::Reflection
