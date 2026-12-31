#include "ground.hpp"

#include <tge/math/constants.hpp>
#include <tge/terrain/grid.hpp>
#include <tge/terrain/height_field.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <random>
#include <span>
#include <utility>

namespace Tge::Terrain
{
namespace
{
constexpr float Reach{ 1000.0f };

class CTerrainRaycastTest : public ::testing::Test
{
protected:

	void SetUp() override { ASSERT_TRUE(m_field.Initialize(MakeTerrain(GetHills, GetTwoSizes())).has_value()); }

	float GetHeightOver(Math::Vec3 const& place) const { return place.y - m_field.FindHeight(Math::Vec2{ place.x, place.z }).value_or(SGroundHeight{ .height = Math::Infinity }).height; }

	CHeightField m_field;
};

//////////////////////////////////////////////////////////////////////////
Math::SRay MakeRay(Math::Vec3 const& from, Math::Vec3 const& to)
{
	return Math::SRay{ .origin = from, .direction = glm::normalize(to - from) };
}
} // namespace

// The first place along the ray where the ground is no longer under it, sought by its heights in steps of a centimetre.
// Negative control: a quad's first triangle taken for both.
//////////////////////////////////////////////////////////////////////////
TEST_F(CTerrainRaycastTest, MeetsTheGroundWhereItsHeightsSaySo)
{
	std::mt19937                          random{ 11u };
	std::uniform_real_distribution<float> along{ -110.0f, 240.0f };
	std::uniform_real_distribution<float> up{ 13.0f, 30.0f };
	uint32_t                              numHits{ 0u };

	for (uint32_t i{ 0u }; i < 150u; ++i)
	{
		Math::Vec3 const             from{ along(random), up(random), along(random) };
		Math::SRay const             ray{ MakeRay(from, Math::Vec3{ along(random), -13.0f, along(random) }) };
		std::optional<SRayHit> const hit{ m_field.Raycast(ray, Reach) };

		ASSERT_TRUE(hit.has_value()) << "Ray " << i;

		float sought{ 0.0f };

		while (GetHeightOver(ray.origin + sought * ray.direction) > 0.0f)
		{
			sought += 0.01f;
		}

		// What the steps may pass over in a hill's crest.
		bool const isGrazed{ hit->distance < sought - 0.02f };
		EXPECT_NEAR(GetHeightOver(ray.origin + hit->distance * ray.direction), 0.0f, 0.001f) << "Ray " << i;
		EXPECT_LE(hit->distance, sought + 0.001f) << "Ray " << i;
		numHits += isGrazed ? 0u : 1u;
	}

	EXPECT_GT(numHits, 145u);
}

// Down on every kind of seam: a quad's corner, its edge and its diagonal, a patch's border, a tile's, and that of two sizes.
// Negative control: each quad judged by its own sign alone.
//////////////////////////////////////////////////////////////////////////
TEST_F(CTerrainRaycastTest, NoRaySlipsThroughASeam)
{
	for (float const x : { 0.0f, 0.5f, 0.75f, 16.0f, 64.0f, 128.0f, 192.0f })
	{
		for (float const z : { 0.0f, 0.5f, 0.75f, 16.0f, 64.0f, 128.0f, 192.0f })
		{
			Math::Vec3 const target{ x, m_field.FindHeight(Math::Vec2{ x, z }).value().height, z };

			for (Math::Vec3 const& way : { Math::Vec3{ 0.0f, 20.0f, 0.0f }, Math::Vec3{ 3.0f, 20.0f, 0.0f }, Math::Vec3{ 0.0f, 20.0f, -3.0f }, Math::Vec3{ -3.0f, 20.0f, 3.0f },
			                               Math::Vec3{ 3.0f, 20.0f, 3.0f }, Math::Vec3{ 0.0f, -20.0f, 0.0f }, Math::Vec3{ -3.0f, -20.0f, -3.0f } })
			{
				std::optional<SRayHit> const hit{ m_field.Raycast(MakeRay(target + way, target), Reach) };

				ASSERT_TRUE(hit.has_value()) << x << ", " << z << " by " << way.x << ", " << way.y << ", " << way.z;
				EXPECT_NEAR(hit->distance, glm::length(way), 0.002f) << x << ", " << z << " by " << way.x << ", " << way.y << ", " << way.z;
			}
		}
	}
}

// Heights in whole steps of 1/64 m a metre apart: every number of the rays below is exact, and so what slips is the walk's fault.
//////////////////////////////////////////////////////////////////////////
template<typename GroundType>
STerrainData MakeSteps(GroundType const& ground, std::span<STilePlace const> const places)
{
	STerrainData data{ .spacing = 1.0f, .heightOffset = 0.0f, .heightStep = 0.015625f, .tiles = {} };

	for (STilePlace const& place : places)
	{
		STile& tile{ data.tiles.emplace_back(STile{ .place = place.place, .level = place.level, .heights = {}, .holes = {} }) };

		for (uint32_t i{ 0u }; i < SamplesPerTile; ++i)
		{
			Math::IVec2 const sample{ static_cast<int32_t>(i % SamplesPerSide), static_cast<int32_t>(i / SamplesPerSide) };
			tile.heights.emplace_back(static_cast<uint16_t>(ground((tile.place * static_cast<int32_t>(QuadsPerTile) + sample) * static_cast<int32_t>(1u << tile.level))));
		}
	}

	return data;
}

// Into a valley and a crest along the border of two tiles, whose lowest or highest line it is. One tile found the ray above it by a rounding, the
// other's box lay above the ray.
// Negative controls: Walk passing a tile by without a step's margin, above it and below it.
//////////////////////////////////////////////////////////////////////////
TEST(TerrainRaycast, NoRaySlipsThroughTheLineWhereTwoTilesMeet)
{
	constexpr float SeamHeight{ 468.75f };

	std::mt19937 random{ 31u };
	auto const   pick = [&random](int32_t const least, int32_t const most) { return least + static_cast<int32_t>(random() % static_cast<uint32_t>(most - least + 1)); };

	for (int32_t const turn : { 1, -1 })
	{
		// Steep, for the rounding of a place along the ray to count in its height.
		auto const   ground = [turn](Math::IVec2 const& at) { return 30'000 + turn * std::min(30'000, ((at.x < 0) ? -4817 : 5081) * at.x); };
		CHeightField field;
		ASSERT_TRUE(field.Initialize(MakeSteps(ground, std::array{ STilePlace{ { -1, 0 } }, STilePlace{ { 0, 0 } } })).has_value());

		uint32_t numRays{ 0u };
		uint32_t numSlipped{ 0u };

		for (uint32_t i{ 0u }; i < 100'000u; ++i)
		{
			// From one side of the ground through the line and as far beyond, where it is on the other.
			Math::Vec3 const at{ 0.0f, SeamHeight, static_cast<float>(pick(30, 98)) };
			Math::Vec3 const way{ static_cast<float>(pick(1, 120) * (pick(0, 1) * 2 - 1)), 0.015625f * static_cast<float>(pick(-40'000, 40'000)), static_cast<float>(pick(-28, 28)) };
			Math::Vec3 const from{ at - way };
			Math::Vec3 const to{ at + way };
			float const      overFrom{ from.y - field.FindHeight(Math::Vec2{ from.x, from.z }).value().height };
			float const      overTo{ to.y - field.FindHeight(Math::Vec2{ to.x, to.z }).value().height };

			if (overFrom * overTo < 0.0f)
			{
				numSlipped += field.Raycast(Math::SRay{ .origin = from, .direction = way * static_cast<float>(2 * pick(0, 52) + 1) }, 2.0f).has_value() ? 0u : 1u;
				++numRays;
			}
		}

		EXPECT_GT(numRays, 20'000u);
		EXPECT_EQ(numSlipped, 0u) << "Turn " << turn;
	}

	// One that did, and by which the margin was found.
	CHeightField field;
	auto const   valley = [](Math::IVec2 const& at) { return 30'000 + ((at.x < 0) ? -217 : 181) * at.x; };
	ASSERT_TRUE(field.Initialize(MakeSteps(valley, std::array{ STilePlace{ { -1, 0 } }, STilePlace{ { 0, 0 } } })).has_value());
	EXPECT_TRUE(field.Raycast(Math::SRay{ .origin = Math::Vec3{ 100.0f, 805.421875f, 32.0f }, .direction = Math::Vec3{ -10'500.0f, -35'350.546875f, 2835.0f } }, 1.0f).has_value());
}

// Up through a peak where four tiles meet: the two it only touches there must not hide on which side of the ground the ray was.
// Negative control: SOnTheWay ordered by enter alone.
//////////////////////////////////////////////////////////////////////////
TEST(TerrainRaycast, NoRaySlipsThroughAPeakWhereTilesMeet)
{
	constexpr float Top{ 468.75f };

	uint32_t numSlipped{ 0u };

	for (int32_t const slope : { 15, 31 })
	{
		// Peaks 64 m apart, one at each corner of a tile.
		auto const ground = [slope](Math::IVec2 const& at)
		{
			int32_t const x{ std::abs(at.x) % 64 };
			int32_t const z{ std::abs(at.y) % 64 };
			return 30'000 - slope * (std::min(x, 64 - x) + std::min(z, 64 - z));
		};

		CHeightField field;
		ASSERT_TRUE(field.Initialize(MakeSteps(ground, GetTwoSizes())).has_value());

		for (int32_t away{ 1 }; away < 200; ++away)
		{
			for (float const turns : { 1.0f, 3.0f, 7.0f, 11.0f, 13.0f })
			{
				Math::Vec3 const way{ static_cast<float>(-away), 1.75f * static_cast<float>(away) + 2.25f, static_cast<float>(-away) };
				numSlipped += field.Raycast(Math::SRay{ .origin = Math::Vec3{ 0.0f, Top, 0.0f } - way, .direction = way * turns }, 1.13f).has_value() ? 0u : 1u;
			}
		}
	}

	EXPECT_EQ(numSlipped, 0u);
}

// The tile that lies nearer along it hangs from the one parent or the other, and both have the ray over the same stretch.
// Negative control: the first hit kept.
//////////////////////////////////////////////////////////////////////////
TEST(TerrainRaycast, AlongABorderItMeetsTheNearerGround)
{
	auto const walls = [](Math::IVec2 const& at) { return ((at.x > 40 && at.x < 60) || at.x > 200) ? 640 : 0; };

	for (int32_t const nearer : { -1, 0 })
	{
		CHeightField field;
		// The others make them hang from parents at all.
		ASSERT_TRUE(field.Initialize(MakeSteps(walls, std::array{ STilePlace{ { 0, nearer } }, STilePlace{ { 1, -1 - nearer } }, STilePlace{ { 3, 3 } }, STilePlace{ { 3, -4 } },
		                                                          STilePlace{ { -4, 3 } } })).has_value());

		std::optional<SRayHit> const hit{ field.Raycast(Math::SRay{ .origin = Math::Vec3{ 1.0f, 5.0f, 0.0f }, .direction = Math::Vec3UnitX }, 1000.0f) };
		ASSERT_TRUE(hit.has_value());
		EXPECT_EQ(hit->distance, 39.5f) << "The nearer in row " << nearer;
	}
}

//////////////////////////////////////////////////////////////////////////
TEST_F(CTerrainRaycastTest, EndsAtItsReach)
{
	Math::SRay const ray{ MakeRay(Math::Vec3{ 10.3f, 100.0f, 20.7f }, Math::Vec3{ 10.3f, 0.0f, 20.7f }) };
	float const      distance{ 100.0f - m_field.FindHeight(Math::Vec2{ 10.3f, 20.7f }).value().height };

	EXPECT_FALSE(m_field.Raycast(ray, distance - 0.01f).has_value());
	EXPECT_TRUE(m_field.Raycast(ray, distance + 0.01f).has_value());
}

//////////////////////////////////////////////////////////////////////////
TEST_F(CTerrainRaycastTest, MissesBesideTheGroundAndOverIt)
{
	EXPECT_FALSE(m_field.Raycast(MakeRay(Math::Vec3{ -200.0f, 50.0f, 0.0f }, Math::Vec3{ -200.0f, 0.0f, 1.0f }), Reach).has_value()) << "Beside it";
	EXPECT_FALSE(m_field.Raycast(MakeRay(Math::Vec3{ 0.0f, 12.5f, 0.0f }, Math::Vec3{ 100.0f, 12.5f, 40.0f }), Reach).has_value()) << "Level, over its hills";
	EXPECT_FALSE(m_field.Raycast(MakeRay(Math::Vec3{ 0.0f, 13.0f, 0.0f }, Math::Vec3{ 0.0f, 14.0f, 0.0f }), Reach).has_value()) << "Up";
	EXPECT_FALSE(m_field.Raycast(Math::SRay{ .origin = Math::Vec3Zero, .direction = Math::Vec3Zero }, Reach).has_value()) << "Nowhere";
	EXPECT_FALSE(m_field.Raycast(Math::SRay{ .origin = Math::Vec3{ NAN, 90.0f, 0.0f }, .direction = Math::Vec3Down }, Reach).has_value()) << "From no place";
}

//////////////////////////////////////////////////////////////////////////
TEST(TerrainRaycast, AHoleLetsTheRayOnToTheGroundBehindIt)
{
	constexpr float Step{ 0.3f * Spacing };

	STerrainData data{ MakeTerrain(GetRamp, std::array{ STilePlace{} }) };
	data.tiles.front().holes.resize(HoleWordsPerTile);

	// From x = 10 to 26 m, all along z.
	for (uint32_t z{ 0u }; z < QuadsPerTile; ++z)
	{
		for (uint32_t x{ 20u }; x < 52u; ++x)
		{
			data.tiles.front().holes[z * HoleWordsPerRow + x / 32u] |= 1u << (x % 32u);
		}
	}

	CHeightField field;
	ASSERT_TRUE(field.Initialize(std::move(data)).has_value());

	// Through the hole at x = 18, where the ramp stands 5.4 m high less what z takes, and from under it up to the ground at 30.
	Math::Vec3 const             through{ 18.0f, 0.3f * 18.0f - 0.1f * 20.0f, 20.0f };
	Math::Vec3 const             beyond{ 30.0f, 0.3f * 30.0f - 0.1f * 20.0f, 20.0f };
	Math::SRay const             ray{ .origin = Math::Vec3{ through.x, through.y - 2.0f, through.z }, .direction = glm::normalize(beyond - Math::Vec3{ through.x, through.y - 2.0f, through.z }) };
	Math::SRay const             down{ .origin = through + Math::Vec3{ 0.0f, 5.0f, 0.0f }, .direction = Math::Vec3Down };
	std::optional<SRayHit> const hit{ field.Raycast(ray, Reach) };

	EXPECT_FALSE(field.Raycast(down, Reach).has_value());
	ASSERT_TRUE(hit.has_value());
	EXPECT_NEAR((ray.origin + hit->distance * ray.direction).x, 30.0f, Step);
}

// Negative control: the rise not divided by the spacing.
//////////////////////////////////////////////////////////////////////////
TEST(TerrainRaycast, TheNormalIsTheTriangles)
{
	CHeightField field;
	ASSERT_TRUE(field.Initialize(MakeTerrain(GetRamp, GetTwoSizes())).has_value());

	Math::Vec3 const normal{ glm::normalize(Math::Vec3{ -0.3f, 1.0f, 0.1f }) };

	for (Math::Vec2 const& place : { Math::Vec2{ 20.2f, 30.3f }, Math::Vec2{ -60.4f, 100.9f } })
	{
		std::optional<SRayHit> const hit{ field.Raycast(Math::SRay{ .origin = Math::Vec3{ place.x, 100.0f, place.y }, .direction = Math::Vec3Down }, Reach) };

		ASSERT_TRUE(hit.has_value());
		EXPECT_NEAR(glm::length(hit->normal - normal), 0.0f, 2.0f * HeightStep / Spacing);
	}
}
} // namespace Tge::Terrain
