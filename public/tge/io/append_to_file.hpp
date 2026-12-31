#pragma once

#include <tge/io/write_file_atomically.hpp>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <system_error>

namespace Tge::IO
{
// Puts what `give` hands out behind the first `size` bytes of a file that is there, for whatever follows them. Those stay as they are: who has the file open goes on reading them. After an error,
// the sink's or its own, the file ends behind them; after a crash anything may follow them.
std::expected<void, std::error_code> AppendToFile(std::filesystem::path const& path, uint64_t size, std::function<std::error_code(TFileSink const&)> const& give);
} // namespace Tge::IO
