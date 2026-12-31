#include <tge/io/file_appender.hpp>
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
HANDLE GetHandle(intptr_t const file)
{
	return reinterpret_cast<HANDLE>(file);
}
} // namespace

//////////////////////////////////////////////////////////////////////////
CFileAppender::~CFileAppender()
{
	if (m_file != None)
	{
		CloseHandle(GetHandle(m_file));
	}
}

//////////////////////////////////////////////////////////////////////////
// Shared with whoever reads it or puts another in its place, and with nobody who writes to it.
std::expected<void, std::error_code> CFileAppender::Open(std::filesystem::path const& path)
{
	std::error_code error{};
	m_file = reinterpret_cast<intptr_t>(CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));

	if (m_file == None)
	{
		error = (GetLastError() == ERROR_SHARING_VIOLATION) ? std::make_error_code(std::errc::device_or_resource_busy) : GetLastSystemError();
	}
	else if (GetFileType(GetHandle(m_file)) != FILE_TYPE_DISK)
	{
		error = std::make_error_code(std::errc::invalid_argument);
	}

	return (error == std::error_code{}) ? std::expected<void, std::error_code>{} : std::unexpected{ error };
}

//////////////////////////////////////////////////////////////////////////
bool CFileAppender::IsAt(std::filesystem::path const& path) const
{
	BY_HANDLE_FILE_INFORMATION own{};
	BY_HANDLE_FILE_INFORMATION there{};
	HANDLE const               other{ CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr) };
	bool const                 isKnown{ other != INVALID_HANDLE_VALUE && GetFileInformationByHandle(other, &there) != 0 && GetFileInformationByHandle(GetHandle(m_file), &own) != 0 };

	if (other != INVALID_HANDLE_VALUE)
	{
		CloseHandle(other);
	}

	return isKnown && own.dwVolumeSerialNumber == there.dwVolumeSerialNumber && own.nFileIndexHigh == there.nFileIndexHigh && own.nFileIndexLow == there.nFileIndexLow;
}

//////////////////////////////////////////////////////////////////////////
std::error_code CFileAppender::CutTo(uint64_t const size)
{
	std::error_code     error{};
	LARGE_INTEGER       now{};
	LARGE_INTEGER const at{ .QuadPart = static_cast<LONGLONG>(size) };

	if (GetFileSizeEx(GetHandle(m_file), &now) == 0)
	{
		error = GetLastSystemError();
	}
	else if (static_cast<uint64_t>(now.QuadPart) < size)
	{
		error = std::make_error_code(std::errc::invalid_argument);
	}
	else if (SetFilePointerEx(GetHandle(m_file), at, nullptr, FILE_BEGIN) == 0 || SetEndOfFile(GetHandle(m_file)) == 0)
	{
		error = GetLastSystemError();
	}

	return error;
}

//////////////////////////////////////////////////////////////////////////
std::error_code CFileAppender::Write(std::string_view const content)
{
	return WriteAll(GetHandle(m_file), content);
}

//////////////////////////////////////////////////////////////////////////
std::error_code CFileAppender::Flush()
{
	return (FlushFileBuffers(GetHandle(m_file)) != 0) ? std::error_code{} : GetLastSystemError();
}
} // namespace Tge::IO
