#include <tge/io/append_to_file.hpp>
#include "io/windows/write_all.hpp"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif // WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif // NOMINMAX
#include <windows.h>

namespace Tge::IO
{
namespace
{
//////////////////////////////////////////////////////////////////////////
std::error_code GetLastSystemError()
{
	return std::error_code{ static_cast<int>(GetLastError()), std::system_category() };
}

//////////////////////////////////////////////////////////////////////////
// And leaves the file standing there.
bool CutTo(HANDLE const file, uint64_t const size)
{
	LARGE_INTEGER const at{ .QuadPart = static_cast<LONGLONG>(size) };

	return SetFilePointerEx(file, at, nullptr, FILE_BEGIN) != 0 && SetEndOfFile(file) != 0;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// Shared with whoever reads it.
std::expected<void, std::error_code> AppendToFile(std::filesystem::path const& path, uint64_t const size, std::function<std::error_code(TFileSink const&)> const& give)
{
	std::error_code error{};
	LARGE_INTEGER   now{};
	HANDLE const    file{ CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr) };

	if (file == INVALID_HANDLE_VALUE || GetFileSizeEx(file, &now) == 0)
	{
		error = GetLastSystemError();
	}
	else if (static_cast<uint64_t>(now.QuadPart) < size)
	{
		error = std::make_error_code(std::errc::invalid_argument);
	}
	else if (!CutTo(file, size))
	{
		error = GetLastSystemError();
	}
	else
	{
		error = give([file](std::string_view const content) { return WriteAll(file, content); });
		error = (error == std::error_code{} && FlushFileBuffers(file) == 0) ? GetLastSystemError() : error;

		if (error != std::error_code{} && !CutTo(file, size))
		{
			error = GetLastSystemError();
		}
	}

	if (file != INVALID_HANDLE_VALUE)
	{
		CloseHandle(file);
	}

	return (error == std::error_code{}) ? std::expected<void, std::error_code>{} : std::unexpected{ error };
}
} // namespace Tge::IO
