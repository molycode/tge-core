#pragma once

#include <tge/non_copyable.hpp>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <span>
#include <system_error>

namespace Tge::IO
{
// A file of which parts are read, by any number of threads at once. It goes on being the file that was opened though WriteFileAtomically puts another in its place.
class CFileReader final : SNoCopyNoMove
{
public:

	CFileReader() = default;
	// Closes it: whoever reads last lets go of it, in whichever thread that is.
	~CFileReader();

	// Once.
	std::expected<void, std::error_code> Open(std::filesystem::path const& path);

	uint64_t GetSize() const { return m_size; }

	// All that is asked for, or why not.
	std::expected<void, std::error_code> Read(uint64_t offset, std::span<std::byte> outBytes) const;

private:

	static constexpr intptr_t None{ -1 };

	intptr_t m_file{ None };  // the platform's
	uint64_t m_size{ 0u };
};
} // namespace Tge::IO
