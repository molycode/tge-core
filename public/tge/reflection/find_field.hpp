#pragma once

#include <tge/reflection/type_info.hpp>

#include <string_view>

namespace Tge::Reflection
{
// By its name or a former one, none where the type has no such field.
SFieldInfo const* FindField(STypeInfo const& type, std::string_view name);
} // namespace Tge::Reflection
