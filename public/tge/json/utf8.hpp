#pragma once

#include <cstddef>
#include <string_view>

namespace Tge::Json
{
// The bytes of the well-formed UTF-8 character the text begins with, 0 where it begins with none.
size_t GetCharacterLength(std::string_view text);

bool IsUtf8(std::string_view text);
} // namespace Tge::Json
