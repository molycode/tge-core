#pragma once

#include <tge/reflection/type_info.hpp>

#include <string>
#include <string_view>

namespace Tge::Serialization::Impl
{
// What the reader says of a node, as the end of a sentence. In a unit of their own, as each would else take its room on the stack of functions that call
// themselves for every level of a file, and a web program's stack is 64 KiB.
std::string DescribeRow(Reflection::STypeInfo const& type);
std::string DescribeNone(Reflection::STypeInfo const& type);
std::string DescribeMissing(Reflection::SFieldInfo const& field);
std::string DescribeFaulty(Reflection::SFieldInfo const& field, std::string_view fault);
std::string DescribeFormer(Reflection::SFieldInfo const& field);
std::string DescribeUnknown(Reflection::STypeInfo const& type, std::string_view name);

// Empty for a value within its field's range. Within a list or a row, it says of which value.
std::string DescribeRangeFault(Reflection::SFieldInfo const& field, void const* pValue);
} // namespace Tge::Serialization::Impl
