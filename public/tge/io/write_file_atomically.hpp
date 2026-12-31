#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <string_view>
#include <system_error>

namespace Tge::IO
{
std::expected<void, std::error_code> WriteFileAtomically(std::filesystem::path const& path, std::string_view content);

// Takes a piece of a file's content that comes after those before it. After an error no more of it is wanted.
using TFileSink = std::function<std::error_code(std::string_view)>;

// Of a content that need not be there all at once: `give` hands it to the sink. An error of the sink's or its own leaves the file as it was.
std::expected<void, std::error_code> WriteFileAtomically(std::filesystem::path const& path, std::function<std::error_code(TFileSink const&)> const& give);
} // namespace Tge::IO
