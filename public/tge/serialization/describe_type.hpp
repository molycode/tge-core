#pragma once

#include <tge/serialization/type_schema.hpp>

#include <tge/reflection/type_info.hpp>

namespace Tge::Serialization
{
// What a described object's description says, of all that is saved. Its rules between fields are code and stay behind.
STypeSchema DescribeType(Reflection::STypeInfo const& type);
} // namespace Tge::Serialization
