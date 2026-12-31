#pragma once

#include <tge/serialization/issue.hpp>
#include <tge/serialization/scope.hpp>

#include <tge/json/document.hpp>
#include <tge/reflection/get_type_info.hpp>

#include <vector>

namespace Tge::Serialization
{
// A value as a node of the document, by its type's description: of an object only what is not its default, and of an optional that holds a value
// what that one is, `{}` for one at its defaults, since an optional that is not there says something else. What no file can hold, a number that is
// not finite, a text that is no UTF-8 or a number an enum has no name for, is left out with an issue.
Json::SNode& WriteValue(Json::CDocument& document, Reflection::STypeInfo const& type, void const* pValue, EScope scope, std::vector<SIssue>& issues);

//////////////////////////////////////////////////////////////////////////
template <typename T>
Json::SNode& Write(Json::CDocument& document, T const& value, std::vector<SIssue>& issues, EScope const scope = EScope::Changes)
{
	return WriteValue(document, Reflection::GetTypeInfo<T>(), &value, scope, issues);
}
} // namespace Tge::Serialization
