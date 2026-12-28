#include <tge/light/flickering.hpp>

#include <tge/light/flicker.hpp>
#include <tge/math/functions.hpp>

#include <array>
#include <cmath>
#include <cstdint>

namespace Tge::Light
{
namespace
{
constexpr uint32_t NumSizes{ 3u };

// Of the rate: no two in a whole ratio, or the flicker would repeat to the eye.
constexpr std::array<double, NumSizes> Paces{ 0.19, 0.47, 1.0 };
// One in sum, so that nothing strays further than it is told to.
constexpr std::array<float, NumSizes>  Weights{ 0.45f, 0.33f, 0.22f };

//////////////////////////////////////////////////////////////////////////
constexpr uint32_t Hash(uint32_t value)
{
	value = (value ^ (value >> 16u)) * 0x7FEB352Du;
	value = (value ^ (value >> 15u)) * 0x846CA68Bu;

	return value ^ (value >> 16u);
}

// From -1 to 1, evenly.
//////////////////////////////////////////////////////////////////////////
float GetCorner(int64_t const step, uint32_t const stream)
{
	uint32_t const hash{ Hash(Hash(static_cast<uint32_t>(step)) ^ stream) };

	return (static_cast<float>(hash >> 8u) / 8388607.5f) - 1.0f;
}

// From -1 to 1, 0 in the mean.
//////////////////////////////////////////////////////////////////////////
float GetNoise(double const turns, uint32_t const stream)
{
	float noise{ 0.0f };

	for (uint32_t size{ 0u }; size < NumSizes; ++size)
	{
		double const  at{ turns * Paces[size] };
		double const  cell{ std::floor(at) };
		int64_t const step{ static_cast<int64_t>(cell) };
		float const   within{ static_cast<float>(at - cell) };
		float const   share{ within * within * within * (within * (within * 6.0f - 15.0f) + 10.0f) };
		uint32_t const own{ Hash(stream + size) };

		noise += Weights[size] * Math::Lerp(GetCorner(step, own), GetCorner(step + 1, own), share);
	}

	return noise;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
bool IsSteady(SFlicker const& flicker)
{
	return (flicker.rate <= 0.0f) || ((flicker.amount == 0.0f) && (flicker.sway == 0.0f));
}

//////////////////////////////////////////////////////////////////////////
SFlickerMoment GetFlickerMoment(SFlicker const& flicker, uint32_t const seed, double const seconds)
{
	SFlickerMoment moment;

	if (!IsSteady(flicker))
	{
		double const   turns{ seconds * static_cast<double>(flicker.rate) };
		uint32_t const stream{ Hash(seed) };

		moment.intensity = 1.0f + (flicker.amount * GetNoise(turns, stream));
		moment.offset    = flicker.sway * Math::Vec3{ GetNoise(turns, stream + 16u), GetNoise(turns, stream + 32u), GetNoise(turns, stream + 48u) };
	}

	return moment;
}
} // namespace Tge::Light
