#include <tge/io/file_reader.hpp>
#include <algorithm>
#include <limits>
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
HANDLE GetHandle(intptr_t const file)
{
	return reinterpret_cast<HANDLE>(file);
}
} // namespace

//////////////////////////////////////////////////////////////////////////
CFileReader::~CFileReader()
{
	if (m_file != None)
	{
		CloseHandle(GetHandle(m_file));
	}
}

//////////////////////////////////////////////////////////////////////////
// Shared for deletion, else a reader would make WriteFileAtomically fail.
std::expected<void, std::error_code> CFileReader::Open(std::filesystem::path const& path)
{
	std::error_code            error{};
	BY_HANDLE_FILE_INFORMATION information{};
	LARGE_INTEGER              size{};

	m_file = reinterpret_cast<intptr_t>(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
		FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_RANDOM_ACCESS, nullptr));

	if (m_file == None)
	{
		error = GetLastSystemError();
	}
	else if (GetFileType(GetHandle(m_file)) != FILE_TYPE_DISK)
	{
		error = std::make_error_code(std::errc::invalid_argument);
	}
	else if (GetFileInformationByHandle(GetHandle(m_file), &information) == 0 || GetFileSizeEx(GetHandle(m_file), &size) == 0)
	{
		error = GetLastSystemError();
	}
	else if ((information.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
	{
		error = std::make_error_code(std::errc::is_a_directory);
	}
	else
	{
		m_size = static_cast<uint64_t>(size.QuadPart);
	}

	return (error == std::error_code{}) ? std::expected<void, std::error_code>{} : std::unexpected{ error };
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::error_code> CFileReader::Read(uint64_t const offset, std::span<std::byte> const outBytes) const
{
	std::error_code error{};
	size_t          numRead{ 0u };

	while (error == std::error_code{} && numRead < outBytes.size())
	{
		uint64_t const at{ offset + numRead };
		DWORD const    wanted{ static_cast<DWORD>(std::min<size_t>(outBytes.size() - numRead, std::numeric_limits<DWORD>::max())) };
		DWORD          count{ 0 };
		OVERLAPPED     place{};

		// By its own place, not the handle's, which all threads have in common.
		place.Offset     = static_cast<DWORD>(at);
		place.OffsetHigh = static_cast<DWORD>(at >> 32u);

		if (::ReadFile(GetHandle(m_file), outBytes.data() + numRead, wanted, &count, &place) == 0)
		{
			error = (GetLastError() == ERROR_HANDLE_EOF) ? std::make_error_code(std::errc::result_out_of_range) : GetLastSystemError();
		}
		else if (count == 0)
		{
			error = std::make_error_code(std::errc::result_out_of_range);
		}
		else
		{
			numRead += count;
		}
	}

	return (error == std::error_code{}) ? std::expected<void, std::error_code>{} : std::unexpected{ error };
}
} // namespace Tge::IO
