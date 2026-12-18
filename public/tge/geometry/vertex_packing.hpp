#pragma once

#include <tge/math/functions.hpp>
#include <tge/math/types.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

// SVertex's packed fields, written where a vertex is made and read where the CPU needs one back. The shaders decode the
// same bits in the renderer's tge_vertex_packing.glsl.
namespace Tge::Geometry
{
namespace Impl
{
constexpr float Abs(float const value)
{
	return (value < 0.0f) ? -value : value;
}

constexpr float SignNotZero(float const value)
{
	return (value < 0.0f) ? -1.0f : 1.0f;
}

// To the nearest step of [-1, 1] at this scale, half away from zero.
constexpr uint32_t Quantize(float const value, float const scale)
{
	float const clamped{ (value < -1.0f) ? -1.0f : ((value > 1.0f) ? 1.0f : value) };
	float const scaled{ clamped * scale };

	return static_cast<uint32_t>(static_cast<int32_t>(scaled + ((scaled < 0.0f) ? -0.5f : 0.5f)));
}

// The octahedral map of a direction (Cigolle et al. 2014, "A Survey of Efficient Representations for Independent Unit
// Vectors"), at these scales. What is no direction maps as +Z.
constexpr uint32_t OctEncode(Math::Vec3 const& direction, float const scaleX, float const scaleY, uint32_t const bitsX)
{
	float const l1{ Abs(direction.x) + Abs(direction.y) + Abs(direction.z) };
	bool const  valid{ (l1 > 0.0f) && (l1 <= std::numeric_limits<float>::max()) };
	float const x{ valid ? direction.x / l1 : 0.0f };
	float const y{ valid ? direction.y / l1 : 0.0f };
	bool const  lower{ valid && (direction.z < 0.0f) };
	float const u{ lower ? (1.0f - Abs(y)) * SignNotZero(x) : x };
	float const v{ lower ? (1.0f - Abs(x)) * SignNotZero(y) : y };

	return (Quantize(u, scaleX) & ((1u << bitsX) - 1u)) | (Quantize(v, scaleY) << bitsX);
}

inline Math::Vec3 OctDecode(float const u, float const v)
{
	Math::Vec3 direction{ u, v, 1.0f - std::abs(u) - std::abs(v) };
	float const fold{ std::max(-direction.z, 0.0f) };

	direction.x += (direction.x >= 0.0f) ? -fold : fold;
	direction.y += (direction.y >= 0.0f) ? -fold : fold;

	return Math::Normalize(direction);
}

constexpr uint32_t UnormByte(float const value)
{
	float const clamped{ (value < 0.0f) ? 0.0f : ((value > 1.0f) ? 1.0f : value) };

	return static_cast<uint32_t>(clamped * 255.0f + 0.5f);
}
} // namespace Impl

// Octahedral, a signed 16-bit component each.
constexpr uint32_t PackNormal(Math::Vec3 const& normal)
{
	return Impl::OctEncode(normal, 32767.0f, 32767.0f, 16u);
}

// Octahedral, 16 bits of x and 15 of y, and in the top bit the bitangent's sign: bitangent = cross(normal, tangent) * sign.
constexpr uint32_t PackTangent(Math::Vec3 const& tangent, float const sign)
{
	return (Impl::OctEncode(tangent, 32767.0f, 16383.0f, 16u) & 0x7fffffffu) | ((sign < 0.0f) ? 0x80000000u : 0u);
}

// Linear RGBA, a byte each, red in the low byte.
constexpr uint32_t PackColor(Math::Vec4 const& color)
{
	return Impl::UnormByte(color.x) | (Impl::UnormByte(color.y) << 8u) | (Impl::UnormByte(color.z) << 16u)
	     | (Impl::UnormByte(color.w) << 24u);
}

inline Math::Vec3 UnpackNormal(uint32_t const bits)
{
	float const u{ static_cast<float>(static_cast<int16_t>(bits & 0xffffu)) / 32767.0f };
	float const v{ static_cast<float>(static_cast<int16_t>(bits >> 16u)) / 32767.0f };

	return Impl::OctDecode(std::max(u, -1.0f), std::max(v, -1.0f));
}

// xyz the tangent, w the bitangent's sign.
inline Math::Vec4 UnpackTangent(uint32_t const bits)
{
	int32_t const y15{ static_cast<int32_t>((bits >> 16u) & 0x7fffu) };
	float const   u{ static_cast<float>(static_cast<int16_t>(bits & 0xffffu)) / 32767.0f };
	float const   v{ static_cast<float>((y15 ^ 0x4000) - 0x4000) / 16383.0f };

	return Math::Vec4{ Impl::OctDecode(std::max(u, -1.0f), std::max(v, -1.0f)), ((bits & 0x80000000u) != 0u) ? -1.0f : 1.0f };
}

inline Math::Vec4 UnpackColor(uint32_t const bits)
{
	return Math::Vec4{ static_cast<float>(bits & 0xffu), static_cast<float>((bits >> 8u) & 0xffu),
	                   static_cast<float>((bits >> 16u) & 0xffu), static_cast<float>(bits >> 24u) } / 255.0f;
}
} // namespace Tge::Geometry
