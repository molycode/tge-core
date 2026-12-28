#include <tge/wind/velocity.hpp>

#include <tge/math/functions.hpp>
#include <tge/wind/gusts.hpp>
#include <tge/wind/moment.hpp>
#include <tge/wind/wind.hpp>

#include <array>
#include <cstdint>

// Mirrored by tge-renderer's tge_wind.glsl, which its tests hold to this. The numbers are derived in docs/wind.md.
namespace Tge::Wind
{
namespace
{
// Of each size, for a sum whose standard deviation is 1.
constexpr std::array<float, NumGustSizes> Weights{ 1.773050f, 1.116951f, 0.703635f };

// The standard deviations along the wind, up and across it, over the first.
constexpr Math::Vec3 Shares{ 1.0f, 0.5f, 0.8f };

//////////////////////////////////////////////////////////////////////////
constexpr uint32_t Hash(uint32_t value)
{
	value = (value ^ (value >> 16u)) * 0x7FEB352Du;
	value = (value ^ (value >> 15u)) * 0x846CA68Bu;

	return value ^ (value >> 16u);
}

// From -1 to 1, evenly.
//////////////////////////////////////////////////////////////////////////
Math::Vec3 GetCorner(int32_t const x, int32_t const z, uint32_t const size)
{
	uint32_t const   mask{ static_cast<uint32_t>(GustRepeat / static_cast<double>(GustSizes[size])) - 1u };
	uint32_t const   hash{ Hash((static_cast<uint32_t>(x) & mask) | ((static_cast<uint32_t>(z) & mask) << 12u) | (size << 24u)) };
	Math::Vec3 const steps{ static_cast<float>(hash & 1023u), static_cast<float>((hash >> 10u) & 1023u), static_cast<float>((hash >> 20u) & 1023u) };

	return (steps * 2.0f - 1023.0f) / 1024.0f;
}

//////////////////////////////////////////////////////////////////////////
Math::Vec3 GetLattice(Math::Vec2 const& place, uint32_t const size)
{
	Math::Vec2 const at{ place / GustSizes[size] };
	Math::Vec2 const cell{ Math::Floor(at.x), Math::Floor(at.y) };
	Math::Vec2 const within{ at - cell };
	Math::Vec2 const share{ within * within * within * (within * (within * 6.0f - 15.0f) + 10.0f) };
	int32_t const    x{ static_cast<int32_t>(cell.x) };
	int32_t const    z{ static_cast<int32_t>(cell.y) };

	return Math::Mix(Math::Mix(GetCorner(x, z, size), GetCorner(x + 1, z, size), share.x),
	                 Math::Mix(GetCorner(x, z + 1, size), GetCorner(x + 1, z + 1, size), share.x), share.y);
}
} // namespace

//////////////////////////////////////////////////////////////////////////
Math::Vec2 GetDirection(SWind const& wind)
{
	return Math::Vec2{ Math::Cos(wind.heading), Math::Sin(wind.heading) };
}

//////////////////////////////////////////////////////////////////////////
Math::Vec3 GetVelocity(SWindMoment const& moment, Math::Vec2 const& place)
{
	Math::Vec3 gust{ 0.0f };

	for (uint32_t size = 0u; size < NumGustSizes; ++size)
	{
		gust += Weights[size] * GetLattice(place - moment.carried[size], size);
	}

	gust *= moment.wind.gustiness * Shares;

	Math::Vec2 const direction{ GetDirection(moment.wind) };
	float const      along{ 1.0f + gust.x };

	return moment.wind.speed * Math::Vec3{ along * direction.x - gust.z * direction.y, gust.y, along * direction.y + gust.z * direction.x };
}

//////////////////////////////////////////////////////////////////////////
float GetMaxSpeed(SWind const& wind)
{
	constexpr float Most{ Weights[0] + Weights[1] + Weights[2] };

	return wind.speed * Math::Length(Math::Vec3{ 1.0f, 0.0f, 0.0f } + (wind.gustiness * Most) * Shares);
}
} // namespace Tge::Wind
