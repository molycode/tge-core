#include <tge/io/file_reader.hpp>
#include <cerrno>
#include <fcntl.h>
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
CFileReader::~CFileReader()
{
	if (m_file != None)
	{
		::close(static_cast<int>(m_file));
	}
}

//////////////////////////////////////////////////////////////////////////
// O_NONBLOCK, so a FIFO in the file's place cannot hang the caller; it does not affect a regular file.
std::expected<void, std::error_code> CFileReader::Open(std::filesystem::path const& path)
{
	std::error_code error{};
	struct stat     status{};

	m_file = ::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);

	if (m_file == None || ::fstat(static_cast<int>(m_file), &status) != 0)
	{
		error = GetLastSystemError();
	}
	else if (!S_ISREG(status.st_mode))
	{
		error = std::make_error_code(S_ISDIR(status.st_mode) ? std::errc::is_a_directory : std::errc::invalid_argument);
	}
	else
	{
		m_size = static_cast<uint64_t>(status.st_size);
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
		ssize_t const count{ ::pread(static_cast<int>(m_file), outBytes.data() + numRead, outBytes.size() - numRead, static_cast<off_t>(offset + numRead)) };

		if (count > 0)
		{
			numRead += static_cast<size_t>(count);
		}
		else if (count == 0)
		{
			error = std::make_error_code(std::errc::result_out_of_range);
		}
		else if (errno != EINTR)
		{
			error = GetLastSystemError();
		}
	}

	return (error == std::error_code{}) ? std::expected<void, std::error_code>{} : std::unexpected{ error };
}
} // namespace Tge::IO
