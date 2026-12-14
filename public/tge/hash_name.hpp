#pragma once

#include <concepts>
#include <cstdint>
#include <string_view>

namespace Tge
{
// FNV-1a of a name: the same in every build and standard library, where std::hash is not, so it can be saved.
template <typename THash>
	requires std::same_as<THash, uint32_t> || std::same_as<THash, uint64_t>
constexpr THash HashName(std::string_view const name)
{
	constexpr bool  IsWide{ std::same_as<THash, uint64_t> };
	constexpr THash Prime{ static_cast<THash>(IsWide ? 0x100000001B3ull : 0x01000193ull) };

	THash hash{ static_cast<THash>(IsWide ? 0xCBF29CE484222325ull : 0x811C9DC5ull) };

	for (char const c : name)
	{
		hash = (hash ^ static_cast<uint8_t>(c)) * Prime;
	}

	return hash;
}
} // namespace Tge
