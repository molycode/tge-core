#include <gtest/gtest.h>
#include <tge/geometry/vertex.hpp>
#include <tge/geometry/vertex_packing.hpp>
#include <tge/math/constants.hpp>
#include <tge/math/functions.hpp>

#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

using namespace Tge;

namespace
{
constexpr uint32_t NumDirections{ 20000u };

// Even over the sphere, with the axes and the octahedron's own edges, where its folds are.
std::vector<Math::Vec3> Directions()
{
	std::vector<Math::Vec3> directions{ Math::Vec3UnitX, -Math::Vec3UnitX, Math::Vec3UnitY, -Math::Vec3UnitY, Math::Vec3UnitZ, -Math::Vec3UnitZ,
	                                    Math::Normalize(Math::Vec3{ 1.0f, 1.0f, 0.0f }), Math::Normalize(Math::Vec3{ -1.0f, 1.0f, 0.0f }),
	                                    Math::Normalize(Math::Vec3{ 1.0f, -1.0f, 0.0f }), Math::Normalize(Math::Vec3{ -1.0f, -1.0f, 0.0f }) };

	float const goldenAngle{ std::numbers::pi_v<float> * (3.0f - std::sqrt(5.0f)) };

	for (uint32_t i{ 0u }; i < NumDirections; ++i)
	{
		float const z{ 1.0f - 2.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(NumDirections) };
		float const radius{ std::sqrt(1.0f - z * z) };
		float const phi{ goldenAngle * static_cast<float>(i) };

		directions.emplace_back(radius * std::cos(phi), radius * std::sin(phi), z);
	}

	return directions;
}

// In double, and by the sine as well: a float acos cannot tell apart angles under 0.04 degrees.
double DegreesBetween(Math::Vec3 const& a, Math::Vec3 const& b)
{
	double const cx{ static_cast<double>(a.y) * b.z - static_cast<double>(a.z) * b.y };
	double const cy{ static_cast<double>(a.z) * b.x - static_cast<double>(a.x) * b.z };
	double const cz{ static_cast<double>(a.x) * b.y - static_cast<double>(a.y) * b.x };
	double const dot{ static_cast<double>(a.x) * b.x + static_cast<double>(a.y) * b.y + static_cast<double>(a.z) * b.z };

	return std::atan2(std::sqrt(cx * cx + cy * cy + cz * cz), dot) * 180.0 / std::numbers::pi;
}
} // namespace

// Negative control: eight bits a component.
TEST(VertexPackingTest, ANormalComesBackWithinAHundredthOfADegree)
{
	double worst{ 0.0 };

	for (Math::Vec3 const& direction : Directions())
	{
		worst = std::max(worst, DegreesBetween(Geometry::UnpackNormal(Geometry::PackNormal(direction)), direction));
	}

	EXPECT_LT(worst, 0.01);
}

// Negative control: the y component sign-extended from 16 bits.
TEST(VertexPackingTest, ATangentComesBackWithinTwoHundredthsOfADegree)
{
	double worst{ 0.0 };

	for (Math::Vec3 const& direction : Directions())
	{
		worst = std::max(worst, DegreesBetween(Math::Vec3(Geometry::UnpackTangent(Geometry::PackTangent(direction, 1.0f))), direction));
	}

	EXPECT_LT(worst, 0.02);
}

// Negative control: the sign left out of the top bit.
TEST(VertexPackingTest, ATangentKeepsItsSign)
{
	for (Math::Vec3 const& direction : Directions())
	{
		ASSERT_EQ(Geometry::UnpackTangent(Geometry::PackTangent(direction, -1.0f)).w, -1.0f);
		ASSERT_EQ(Geometry::UnpackTangent(Geometry::PackTangent(direction, 1.0f)).w, 1.0f);
	}
}

// Negative control: truncated rather than rounded.
TEST(VertexPackingTest, AColourComesBackWithinHalfAStep)
{
	float worst{ 0.0f };

	for (uint32_t step{ 0u }; step <= 1000u; ++step)
	{
		float const      level{ static_cast<float>(step) / 1000.0f };
		Math::Vec4 const colour{ level, 1.0f - level, level * 0.5f, 1.0f - level * 0.5f };
		Math::Vec4 const back{ Geometry::UnpackColor(Geometry::PackColor(colour)) };

		for (int channel{ 0 }; channel < 4; ++channel)
		{
			worst = std::max(worst, std::abs(back[channel] - colour[channel]));
		}
	}

	EXPECT_LE(worst, 0.5f / 255.0f + 1.0e-6f);
}

// Negative control: what is no direction mapped to +X.
TEST(VertexPackingTest, WhatIsNoDirectionPacksAsUp)
{
	float const nan{ std::numeric_limits<float>::quiet_NaN() };

	EXPECT_EQ(Geometry::UnpackNormal(Geometry::PackNormal(Math::Vec3Zero)), Math::Vec3UnitZ);
	EXPECT_EQ(Geometry::UnpackNormal(Geometry::PackNormal(Math::Vec3{ nan, 0.0f, 1.0f })), Math::Vec3UnitZ);
}

// Negative control: a zeroed tangent, which decodes as the normal.
TEST(VertexPackingTest, ADefaultVertexsTangentLiesAcrossItsNormal)
{
	Geometry::SVertex const vertex{};

	EXPECT_EQ(Math::Dot(Geometry::UnpackNormal(vertex.normal), Math::Vec3(Geometry::UnpackTangent(vertex.tangent))), 0.0f);
}
