#pragma once

#include <tge/json/layout.hpp>
#include <tge/json/node.hpp>

#include <string>

namespace Tge::Json
{
// The node as text, with a line's end behind it. A root that holds anything is always split. What is no UTF-8 is written as the replacement character.
std::string Print(SNode const& root, SLayout const& layout);

// On one line, with no end of it behind and an object's keys sorted: one text for all that say the same.
std::string PrintLine(SNode const& root);
} // namespace Tge::Json
