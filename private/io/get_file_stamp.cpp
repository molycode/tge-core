#include <tge/io/get_file_stamp.hpp>

#include <algorithm>
#include <system_error>

namespace Tge::IO
{
//////////////////////////////////////////////////////////////////////////
uint64_t GetFileStamp(std::filesystem::path const& path)
{
	// Spreads a size over the bits a write time differs in.
	constexpr uint64_t SizeFactor{ 0x9e37'79b9'7f4a'7c15u };

	std::error_code      error{};
	auto const           writeTime{ std::filesystem::last_write_time(path, error) };
	std::uintmax_t const size{ error ? std::uintmax_t{ 0u } : std::filesystem::file_size(path, error) };
	uint64_t             stamp{ 0u };

	if (!error)
	{
		uint64_t const ticks{ static_cast<uint64_t>(writeTime.time_since_epoch().count()) };

		stamp = std::max(ticks ^ (static_cast<uint64_t>(size) * SizeFactor), uint64_t{ 1u });
	}

	return stamp;
}
} // namespace Tge::IO
