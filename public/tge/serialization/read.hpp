#pragma once

#include <tge/serialization/issue.hpp>

#include <tge/json/node.hpp>
#include <tge/reflection/get_type_info.hpp>

#include <vector>

namespace Tge::Serialization
{
// A value as a node says it, by its type's description. One set of rules for every format (docs/reflection.md):
// a key that is missing leaves the default, and so does a value of the wrong type, out of its range or against the type's own rules, with an
// issue; an unknown key is passed over with one; an entry of a list that lacks what its type requires is left out of it with one.
// False, with the value at its default, where the node is none of the type at all. `pValue` is a default one.
bool ReadValue(Json::SNode const& node, Reflection::STypeInfo const& type, void* pValue, std::vector<SIssue>& issues);

//////////////////////////////////////////////////////////////////////////
template <typename T>
bool Read(Json::SNode const& node, T& outValue, std::vector<SIssue>& issues)
{
	outValue = T{};

	return ReadValue(node, Reflection::GetTypeInfo<T>(), &outValue, issues);
}
} // namespace Tge::Serialization
