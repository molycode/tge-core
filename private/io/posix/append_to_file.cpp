#include <tge/io/append_to_file.hpp>
#include "io/posix/flush_file.hpp"
#include "io/posix/write_all.hpp"
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Tge::IO
{
//////////////////////////////////////////////////////////////////////////
std::expected<void, std::error_code> AppendToFile(std::filesystem::path const& path, uint64_t const size, std::function<std::error_code(TFileSink const&)> const& give)
{
	std::error_code error{};
	int const       file{ ::open(path.c_str(), O_WRONLY | O_CLOEXEC) };
	struct stat     status{};

	if (file < 0 || ::fstat(file, &status) != 0)
	{
		error = std::error_code{ errno, std::system_category() };
	}
	else if (!S_ISREG(status.st_mode) || static_cast<uint64_t>(status.st_size) < size)
	{
		error = std::make_error_code(std::errc::invalid_argument);
	}
	else if (::ftruncate(file, static_cast<off_t>(size)) != 0 || ::lseek(file, static_cast<off_t>(size), SEEK_SET) < 0)
	{
		error = std::error_code{ errno, std::system_category() };
	}
	else
	{
		error = give([file](std::string_view const content) { return WriteAll(file, content); });
		error = (error == std::error_code{}) ? FlushFile(file) : error;

		if (error != std::error_code{} && ::ftruncate(file, static_cast<off_t>(size)) != 0)
		{
			error = std::error_code{ errno, std::system_category() };
		}
	}

	if (file >= 0 && ::close(file) != 0 && error == std::error_code{})
	{
		error = std::error_code{ errno, std::system_category() };
	}

	return (error == std::error_code{}) ? std::expected<void, std::error_code>{} : std::unexpected{ error };
}
} // namespace Tge::IO
