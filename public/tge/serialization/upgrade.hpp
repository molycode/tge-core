#pragma once

#include <tge/serialization/issue.hpp>

#include <tge/json/document.hpp>

#include <cstdint>
#include <vector>

namespace Tge::Serialization
{
// A step from one version of a format to the next, on the text's nodes and before any field is read. What it makes something new of it takes out,
// or the reader names it as unknown. Nobody has looked at the nodes before it: what should be an object may be anything, and only an object takes a child
// with a key.
struct SUpgrade final
{
	uint32_t from{ 0u };
	void   (*apply)(Json::CDocument& document, Json::SNode& root, std::vector<SIssue>& issues){ nullptr };
};
} // namespace Tge::Serialization
