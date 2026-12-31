#pragma once

#include <tge/reflection/get_type_info.hpp>
#include <tge/reflection/type_info.hpp>

namespace Tge::Reflection
{
// By every field, those that are not saved among them. A number equals one of the same value, so 0 and -0 are equal and nothing equals what is no number.
bool AreEqual(STypeInfo const& type, void const* pLeft, void const* pRight);

//////////////////////////////////////////////////////////////////////////
template <typename T>
bool AreEqual(T const& left, T const& right)
{
	return AreEqual(GetTypeInfo<T>(), &left, &right);
}
} // namespace Tge::Reflection
