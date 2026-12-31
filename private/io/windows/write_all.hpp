#pragma once

#include <string_view>
#include <system_error>

namespace Tge::IO
{
// All of it, where the open file stands, which is a HANDLE.
std::error_code WriteAll(void* file, std::string_view content);
} // namespace Tge::IO
