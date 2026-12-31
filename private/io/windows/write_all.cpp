#include "io/windows/write_all.hpp"
#include <algorithm>
#include <cstddef>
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
//////////////////////////////////////////////////////////////////////////
std::error_code WriteAll(void* const file, std::string_view content)
{
	std::error_code error{};
	size_t numWritten{ 0 };

	while (error == std::error_code{} && numWritten < content.size())
	{
		DWORD const wanted{ static_cast<DWORD>(std::min<size_t>(content.size() - numWritten, std::numeric_limits<DWORD>::max())) };
		DWORD count{ 0 };

		if (WriteFile(file, content.data() + numWritten, wanted, &count, nullptr) == 0)
		{
			error = std::error_code{ static_cast<int>(GetLastError()), std::system_category() };
		}
		else if (count == 0)
		{
			error = std::make_error_code(std::errc::io_error);
		}
		else
		{
			numWritten += count;
		}
	}

	return error;
}
} // namespace Tge::IO
