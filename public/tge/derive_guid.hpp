#pragma once

#include <tge/guid.hpp>

#include <string_view>
#include <cstdint>

namespace Tge
{
// The GUID of a name: the same name gives the same GUID wherever and whenever it is asked, so what names a thing
// alike agrees on its GUID without a file between them. RFC 4122 version 5 bits say it was derived and not drawn.
template <typename TGuid>
constexpr TGuid DeriveGuid(std::string_view const name)
{
	constexpr uint64_t FnvPrime{ 0x100000001B3ull };
	constexpr uint64_t FnvOffsetHigh{ 0xCBF29CE484222325ull };
	constexpr uint64_t FnvOffsetLow{ 0x84222325CBF29CE4ull };

	uint64_t high{ FnvOffsetHigh };
	uint64_t low{ FnvOffsetLow };

	for (char const c : name)
	{
		high = (high ^ static_cast<uint8_t>(c)) * FnvPrime;
		low  = (low ^ static_cast<uint8_t>(c)) * FnvPrime;
	}

	return TGuid{ (high & ~0xF000ull) | 0x5000ull, (low & ~(0xC000ull << 48)) | (0x8000ull << 48) };
}
} // namespace Tge
