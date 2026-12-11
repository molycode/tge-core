#pragma once

#include <cstdint>
#include <filesystem>

namespace Tge::IO
{
// Another number once the file was written again, 0 where there is none: of its write time and its size, never its
// content.
uint64_t GetFileStamp(std::filesystem::path const& path);
} // namespace Tge::IO
