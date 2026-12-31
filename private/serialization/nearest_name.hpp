#pragma once

#include <tge/reflection/type_info.hpp>

#include <string_view>

namespace Tge::Serialization::Impl
{
// The field whose name is meant where a key is misspelt by a letter or two, empty where none is near.
std::string_view FindNearestName(Reflection::STypeInfo const& type, std::string_view name);
} // namespace Tge::Serialization::Impl
