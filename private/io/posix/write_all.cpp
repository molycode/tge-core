#include "io/posix/write_all.hpp"
#include <cerrno>
#include <cstddef>
#include <unistd.h>

namespace Tge::IO
{
//////////////////////////////////////////////////////////////////////////
std::error_code WriteAll(int file, std::string_view content)
{
	std::error_code error{};
	size_t numWritten{ 0 };

	while (error == std::error_code{} && numWritten < content.size())
	{
		ssize_t const count{ ::write(file, content.data() + numWritten, content.size() - numWritten) };

		if (count > 0)
		{
			numWritten += static_cast<size_t>(count);
		}
		else if (count == 0)
		{
			error = std::make_error_code(std::errc::io_error);
		}
		else if (errno != EINTR)
		{
			error = std::error_code{ errno, std::system_category() };
		}
	}

	return error;
}
} // namespace Tge::IO
