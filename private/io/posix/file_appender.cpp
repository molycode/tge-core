#include <tge/io/file_appender.hpp>
#include "io/posix/flush_file.hpp"
#include "io/posix/write_all.hpp"
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Tge::IO
{
namespace
{
//////////////////////////////////////////////////////////////////////////
std::error_code GetLastSystemError()
{
	return std::error_code{ errno, std::system_category() };
}
} // namespace

//////////////////////////////////////////////////////////////////////////
CFileAppender::~CFileAppender()
{
	if (m_file != None)
	{
		::close(static_cast<int>(m_file));
	}
}

//////////////////////////////////////////////////////////////////////////
// O_NONBLOCK, so a FIFO in the file's place cannot hang the caller; it does not affect a regular file.
std::expected<void, std::error_code> CFileAppender::Open(std::filesystem::path const& path)
{
	std::error_code error{};
	struct stat     status{};

	m_file = ::open(path.c_str(), O_WRONLY | O_CLOEXEC | O_NONBLOCK);

	if (m_file == None || ::fstat(static_cast<int>(m_file), &status) != 0)
	{
		error = GetLastSystemError();
	}
	else if (!S_ISREG(status.st_mode))
	{
		error = std::make_error_code(std::errc::invalid_argument);
	}
	else if (::flock(static_cast<int>(m_file), LOCK_EX | LOCK_NB) != 0 && errno == EWOULDBLOCK)
	{
		// Any other failure is a file system without locks, where the last to save wins.
		error = std::make_error_code(std::errc::device_or_resource_busy);
	}

	return (error == std::error_code{}) ? std::expected<void, std::error_code>{} : std::unexpected{ error };
}

//////////////////////////////////////////////////////////////////////////
bool CFileAppender::IsAt(std::filesystem::path const& path) const
{
	struct stat own{};
	struct stat there{};

	return ::fstat(static_cast<int>(m_file), &own) == 0 && ::stat(path.c_str(), &there) == 0 && own.st_dev == there.st_dev && own.st_ino == there.st_ino;
}

//////////////////////////////////////////////////////////////////////////
std::error_code CFileAppender::CutTo(uint64_t const size)
{
	int const       file{ static_cast<int>(m_file) };
	std::error_code error{};
	struct stat     status{};

	if (::fstat(file, &status) != 0)
	{
		error = GetLastSystemError();
	}
	else if (static_cast<uint64_t>(status.st_size) < size)
	{
		error = std::make_error_code(std::errc::invalid_argument);
	}
	else if (::ftruncate(file, static_cast<off_t>(size)) != 0 || ::lseek(file, static_cast<off_t>(size), SEEK_SET) < 0)
	{
		error = GetLastSystemError();
	}

	return error;
}

//////////////////////////////////////////////////////////////////////////
std::error_code CFileAppender::Write(std::string_view const content)
{
	return WriteAll(static_cast<int>(m_file), content);
}

//////////////////////////////////////////////////////////////////////////
std::error_code CFileAppender::Flush()
{
	return FlushFile(static_cast<int>(m_file));
}
} // namespace Tge::IO
