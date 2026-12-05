#pragma once

#include <tge/guid.hpp>

#include <random>
#include <cstdint>

namespace Tge
{
// A GUID drawn at random, RFC 4122 version 4. Every bit comes from the system's source, so no engine's seed limits
// how many there can be.
template <typename TGuid>
TGuid GenerateGuid()
{
	std::random_device source;

	auto const draw = [&source]() -> uint64_t
	{
		uint64_t const upper{ static_cast<uint64_t>(source()) & 0xFFFFFFFFull };
		uint64_t const lower{ static_cast<uint64_t>(source()) & 0xFFFFFFFFull };
		return (upper << 32) | lower;
	};

	uint64_t const high{ draw() };
	uint64_t const low{ draw() };

	return TGuid{ (high & ~0xF000ull) | 0x4000ull, (low & ~(0xC000ull << 48)) | (0x8000ull << 48) };
}
} // namespace Tge
