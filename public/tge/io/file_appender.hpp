#pragma once

#include <tge/non_copyable.hpp>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace Tge::IO
{
// A file that is there, of which the first part stays as it is and what follows it is written anew. Whoever has it open goes on reading that part.
class CFileAppender final : SNoCopyNoMove
{
public:

	CFileAppender() = default;
	// Closes it.
	~CFileAppender();

	// Once. The file is one's own until it is closed: another appender's Open of it, in this program or any other, says std::errc::device_or_resource_busy.
	std::expected<void, std::error_code> Open(std::filesystem::path const& path);

	// Whether the open file is still the one there, and none that was put in its place.
	bool IsAt(std::filesystem::path const& path) const;

	// What is written from now on follows the first `size` bytes, and nothing else does. No file is made longer by it.
	std::error_code CutTo(uint64_t size);
	std::error_code Write(std::string_view content);
	// All of it outlives a crash once this returns.
	std::error_code Flush();

private:

	static constexpr intptr_t None{ -1 };

	intptr_t m_file{ None };  // the platform's
};
} // namespace Tge::IO
