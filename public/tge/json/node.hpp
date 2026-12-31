#pragma once

#include <tge/json/kind.hpp>

#include <cstdint>
#include <string_view>

namespace Tge::Json
{
// A value of a JSON text. Its document owns it and what it views, and a list's or an object's children are chained in the order they stand in.
struct SNode final
{
	std::string_view key{};   // in an object, unescaped
	std::string_view text{};  // a text's characters, unescaped, or a number's digits as they are written
	SNode*           pFirst{ nullptr };
	SNode*           pLast{ nullptr };
	SNode*           pNext{ nullptr };
	uint32_t         numChildren{ 0u };
	uint32_t         line{ 0u };  // of the text it was read from, counted from 1; 0 for one that was made
	EKind            kind{ EKind::Null };
	bool             isTrue{ false };
};

// None where the object has no such key. The last of several, which is the one that counts.
SNode*       FindChild(SNode& object, std::string_view key);
SNode const* FindChild(SNode const& object, std::string_view key);

// The child is nobody else's.
void AppendChild(SNode& parent, SNode& child);

// The child belongs to nobody then, and can be put elsewhere.
void RemoveChild(SNode& parent, SNode& child);

// Whether the node is a number that the type holds, and that number. A whole one is stated without a fraction and an exponent, and no
// number is infinite.
bool ToNumber(SNode const& node, float& outNumber);
bool ToNumber(SNode const& node, double& outNumber);
bool ToNumber(SNode const& node, int64_t& outNumber);
bool ToNumber(SNode const& node, uint64_t& outNumber);
} // namespace Tge::Json
