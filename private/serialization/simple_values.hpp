#pragma once

#include <tge/json/node.hpp>
#include <tge/reflection/type_info.hpp>

#include <string>

namespace Tge::Serialization::Impl
{
// Reads a value that holds no other: a number, some numbers, a text, a name. Empty, or the end of a sentence that says why the node is none of its type.
std::string ReadSimpleValue(Json::SNode const& node, Reflection::STypeInfo const& type, void* pValue);
} // namespace Tge::Serialization::Impl
