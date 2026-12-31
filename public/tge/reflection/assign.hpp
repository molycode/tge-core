#pragma once

#include <tge/reflection/type_info.hpp>

namespace Tge::Reflection
{
// `*pTo = *pFrom`, for code that does not know the type.
void Assign(STypeInfo const& type, void* pTo, void const* pFrom);
} // namespace Tge::Reflection
