#pragma once

#include <string_view>
#include <system_error>

namespace Tge::IO
{
// All of it, where the open file stands.
std::error_code WriteAll(int file, std::string_view content);
} // namespace Tge::IO
