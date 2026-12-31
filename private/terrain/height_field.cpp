#include <tge/terrain/height_field.hpp>

#include "find_level_gaps.hpp"
#include "layout.hpp"
#include "tile_rows.hpp"

#include <tge/assert.hpp>
#include <tge/math/constants.hpp>
#include <tge/math/functions.hpp>
#include <tge/terrain/holes.hpp>
#include <tge/terrain/kinds.hpp>
#include <tge/terrain/level_gaps.hpp>
#include <tge/terrain/node_samples.hpp>
#include <tge/terrain/side.hpp>
#include <tge/terrain/terrain_data.hpp>
#include <tge/terrain/terrain_index.hpp>
#include <tge/threading/job_group.hpp>
#include <tge/threading/parallel_for.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <compare>
#include <format>
#include <iterator>
#include <limits>
#include <numeric>
#include <ranges>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace Tge::Terrain
{
namespace
{
constexpr uint32_t MaxLevel{ 16u };
constexpr uint32_t HalfTile{ QuadsPerTile / 2u };

// A lowest sample over every highest.
constexpr uint16_t NoGround{ std::numeric_limits<uint16_t>::max() };

// A float holds each whole number up to here, and so each sample's place in steps.
constexpr int64_t MaxSteps{ 1 << 24 };

// What a node's work takes makes up for handing it to a thread from some four on.
constexpr uint32_t NodesPerJob{ 4u };

// Of SNode, over all fields there are.
std::atomic<uint64_t> gNumEditions{ 0u };

// Of an edition that says what a file holds, and is counted by nobody.
constexpr uint64_t OfContent{ uint64_t{ 1u } << 63u };

constexpr std::string_view CalledOff{ "the job that makes it was called off" };

constexpr std::array<Math::IVec2, NumSides> Beyond{ Math::IVec2{ -1, 0 }, Math::IVec2{ 1, 0 }, Math::IVec2{ 0, -1 }, Math::IVec2{ 0, 1 } };

//////////////////////////////////////////////////////////////////////////
auto GetOrder(STile const& tile)
{
	return std::tuple{ tile.level, tile.place.y, tile.place.x };
}

//////////////////////////////////////////////////////////////////////////
uint16_t GetSample(STile const& tile, uint32_t const x, uint32_t const z)
{
	return tile.heights[z * SamplesPerSide + x];
}

//////////////////////////////////////////////////////////////////////////
uint16_t GetKinds(STile const& tile, uint32_t const sample)
{
	return tile.kinds.empty() ? uint16_t{ 0u } : tile.kinds[sample];
}

//////////////////////////////////////////////////////////////////////////
void AddHole(STile& tile, uint32_t const x, uint32_t const z)
{
	tile.holes.resize(HoleWordsPerTile);
	tile.holes[z * HoleWordsPerRow + x / 32u] |= 1u << (x % 32u);
}

//////////////////////////////////////////////////////////////////////////
bool IsWhole(STile const& tile)
{
	auto const isPart = [](auto const& part, uint32_t const size) { return part.empty() || part.size() == size; };

	return tile.heights.size() == SamplesPerTile && isPart(tile.holes, HoleWordsPerTile) && isPart(tile.kinds, SamplesPerTile) && isPart(tile.painted, PaintedWordsPerTile);
}

//////////////////////////////////////////////////////////////////////////
Math::IVec2 GetParentPlace(Math::IVec2 const& place)
{
	return Math::IVec2{ place.x >> 1, place.y >> 1 };
}

//////////////////////////////////////////////////////////////////////////
uint32_t FindNodeIn(SLayout const& layout, uint32_t const level, Math::IVec2 const& place)
{
	auto const placeOf = [](Math::IVec2 const& of) { return std::pair{ of.y, of.x }; };
	auto const first{ layout.places.begin() + layout.levelStarts[level] };
	auto const last{ layout.places.begin() + layout.levelStarts[level + 1u] };
	auto const found{ std::ranges::lower_bound(first, last, placeOf(place), {}, placeOf) };

	return (found != last && *found == place) ? static_cast<uint32_t>(found - layout.places.begin()) : InvalidIndex;
}

// The sample that far along a side, and the quad: of the side's own row or column.
//////////////////////////////////////////////////////////////////////////
Math::UVec2 GetAlong(ESide const side, uint32_t const along, uint32_t const last)
{
	switch (side)
	{
		case ESide::LeastX: return Math::UVec2{ 0u, along };
		case ESide::MostX:  return Math::UVec2{ last, along };
		case ESide::LeastZ: return Math::UVec2{ along, 0u };
		case ESide::MostZ:  return Math::UVec2{ along, last };
	}

	TGE_UNREACHABLE("A tile has four sides");
}

//////////////////////////////////////////////////////////////////////////
uint16_t GetGiven(SNode const& node, Math::UVec2 const& sample)
{
	uint16_t height{ GetSample(node.tile, sample.x, sample.y) };

	if (!node.givenEdges.empty())
	{
		if (sample.x == 0u || sample.x == QuadsPerTile)
		{
			height = node.givenEdges[std::to_underlying((sample.x == 0u) ? ESide::LeastX : ESide::MostX) * SamplesPerSide + sample.y];
		}
		else if (sample.y == 0u || sample.y == QuadsPerTile)
		{
			height = node.givenEdges[std::to_underlying((sample.y == 0u) ? ESide::LeastZ : ESide::MostZ) * SamplesPerSide + sample.x];
		}
	}

	return height;
}

//////////////////////////////////////////////////////////////////////////
void KeepGivenEdges(SNode& node)
{
	node.givenEdges.reserve(size_t{ NumSides } * SamplesPerSide);

	for (uint32_t i{ 0u }; i < NumSides * SamplesPerSide; ++i)
	{
		Math::UVec2 const sample{ GetAlong(static_cast<ESide>(i / SamplesPerSide), i % SamplesPerSide, QuadsPerTile) };
		node.givenEdges.emplace_back(GetSample(node.tile, sample.x, sample.y));
	}
}

// Whether two tiles have a sample in common, at a corner too.
//////////////////////////////////////////////////////////////////////////
bool DoTouch(STile const& one, STile const& other)
{
	int64_t const sizeOfOne{ int64_t{ 1 } << one.level };
	int64_t const sizeOfOther{ int64_t{ 1 } << other.level };

	auto const doAlong = [&](int32_t const placeOfOne, int32_t const placeOfOther)
	{
		return placeOfOne * sizeOfOne <= (placeOfOther + int64_t{ 1 }) * sizeOfOther && placeOfOther * sizeOfOther <= (placeOfOne + int64_t{ 1 }) * sizeOfOne;
	};

	return doAlong(one.place.x, other.place.x) && doAlong(one.place.y, other.place.y);
}

// Of two that do: whether each sample they share, and both have ground at, is the same.
//////////////////////////////////////////////////////////////////////////
bool DoAgree(STile const& one, STile const& other)
{
	int32_t const     stepOfOne{ 1 << one.level };
	int32_t const     stepOfOther{ 1 << other.level };
	int32_t const     step{ Math::Max(stepOfOne, stepOfOther) };
	Math::IVec2 const leastOfOne{ one.place * static_cast<int32_t>(QuadsPerTile) * stepOfOne };
	Math::IVec2 const leastOfOther{ other.place * static_cast<int32_t>(QuadsPerTile) * stepOfOther };
	Math::IVec2 const most{ glm::min(leastOfOne + static_cast<int32_t>(QuadsPerTile) * stepOfOne, leastOfOther + static_cast<int32_t>(QuadsPerTile) * stepOfOther) };

	// A sample of both: CheckSizes has seen that along an edge the one is twice as large as the other at most, and beyond that they meet in a corner.
	Math::IVec2 const least{ glm::max(leastOfOne, leastOfOther) };
	bool              doAgree{ true };

	for (int32_t z{ least.y }; z <= most.y && doAgree; z += step)
	{
		for (int32_t x{ least.x }; x <= most.x && doAgree; x += step)
		{
			Math::UVec2 const ofOne{ (Math::IVec2{ x, z } - leastOfOne) / stepOfOne };
			Math::UVec2 const ofOther{ (Math::IVec2{ x, z } - leastOfOther) / stepOfOther };

			doAgree = !HasGroundAt(one, ofOne.x, ofOne.y) || !HasGroundAt(other, ofOther.x, ofOther.y)
			       || (GetSample(one, ofOne.x, ofOne.y) == GetSample(other, ofOther.x, ofOther.y)
			           && GetKinds(one, ofOne.y * SamplesPerSide + ofOne.x) == GetKinds(other, ofOther.y * SamplesPerSide + ofOther.x));
		}
	}

	return doAgree;
}

//////////////////////////////////////////////////////////////////////////
// Of a tile's quads whether each is missing.
std::vector<uint8_t> FindMissing(STile const& tile)
{
	std::vector<uint8_t> isMissing(size_t{ QuadsPerTile } * QuadsPerTile, 0u);

	for (uint32_t quad{ 0u }; quad < isMissing.size() && !tile.holes.empty(); ++quad)
	{
		isMissing[quad] = static_cast<uint8_t>((tile.holes[quad / 32u] >> (quad % 32u)) & 1u);
	}

	return isMissing;
}

//////////////////////////////////////////////////////////////////////////
// HasGroundAt of all its samples, for less than that asked of each.
std::vector<uint8_t> FindGround(STile const& tile)
{
	std::vector<uint8_t> hasGround(SamplesPerTile, tile.holes.empty() ? uint8_t{ 1u } : uint8_t{ 0u });

	if (!tile.holes.empty())
	{
		std::vector<uint8_t> const isMissing{ FindMissing(tile) };

		for (uint32_t z{ 0u }; z < QuadsPerTile; ++z)
		{
			uint8_t const* const pQuads{ isMissing.data() + size_t{ z } * QuadsPerTile };
			uint8_t* const       pLeast{ hasGround.data() + size_t{ z } * SamplesPerSide };
			uint8_t* const       pMost{ pLeast + SamplesPerSide };

			for (uint32_t const beyond : { 0u, 1u })
			{
				for (uint32_t x{ 0u }; x < QuadsPerTile; ++x)
				{
					pLeast[x + beyond] |= static_cast<uint8_t>(pQuads[x] ^ 1u);
					pMost[x + beyond]  |= static_cast<uint8_t>(pQuads[x] ^ 1u);
				}
			}
		}
	}

	return hasGround;
}

//////////////////////////////////////////////////////////////////////////
// Asks for each sample without ground to be given what the nearest one with some has: carry(from, to).
void SpreadOverHoles(STile const& tile, auto const& carry)
{
	std::vector<uint32_t> reached;
	std::vector<uint8_t>  isReached{ tile.holes.empty() ? std::vector<uint8_t>{} : FindGround(tile) };

	// From the rims: what lies amid the ground leads nowhere.
	for (uint32_t i{ 0u }; i < isReached.size(); ++i)
	{
		uint32_t const x{ i % SamplesPerSide };
		uint32_t const z{ i / SamplesPerSide };

		if (isReached[i] != 0u
		    && ((x > 0u && isReached[i - 1u] == 0u) || (x < QuadsPerTile && isReached[i + 1u] == 0u) || (z > 0u && isReached[i - SamplesPerSide] == 0u)
		        || (z < QuadsPerTile && isReached[i + SamplesPerSide] == 0u)))
		{
			reached.emplace_back(i);
		}
	}

	for (size_t next{ 0u }; next < reached.size(); ++next)
	{
		uint32_t const from{ reached[next] };
		uint32_t const x{ from % SamplesPerSide };
		uint32_t const z{ from / SamplesPerSide };

		auto const goTo = [&](bool const isInside, uint32_t const to)
		{
			if (isInside && isReached[to] == 0u)
			{
				carry(from, to);
				isReached[to] = 1u;
				reached.emplace_back(to);
			}
		};

		goTo(x > 0u, from - 1u);
		goTo(x < QuadsPerTile, from + 1u);
		goTo(z > 0u, from - SamplesPerSide);
		goTo(z < QuadsPerTile, from + SamplesPerSide);
	}
}

// Under a hole the ground goes on as high as what is nearest, and of its kinds: a corner of the quads at its rim melts there where the next level has no ground.
//////////////////////////////////////////////////////////////////////////
void FillHoles(STile& tile)
{
	SpreadOverHoles(tile, [&tile](uint32_t const from, uint32_t const to)
	{
		tile.heights[to] = tile.heights[from];

		if (!tile.kinds.empty())
		{
			tile.kinds[to] = tile.kinds[from];
		}
	});
}

// slopeOfStep: by how much the ground rises a metre where one sample is a step of the heights over the next.
//////////////////////////////////////////////////////////////////////////
void MakeNormals(SNode& node, SNodeRing const& ring, float const slopeOfStep)
{
	// The tile's samples and one more each way, its neighbours'. Not a number where there is no ground, and no slope is taken from there.
	constexpr uint32_t Width{ SamplesPerSide + 2u };
	std::vector<float> heights(size_t{ Width } * Width, std::numeric_limits<float>::quiet_NaN());

	std::vector<uint8_t> const hasGround{ FindGround(node.tile) };

	for (uint32_t z{ 0u }; z < SamplesPerSide; ++z)
	{
		uint16_t const* const pHeights{ node.tile.heights.data() + size_t{ z } * SamplesPerSide };
		uint8_t const* const  pGround{ hasGround.data() + size_t{ z } * SamplesPerSide };
		float* const          pRow{ heights.data() + size_t{ z + 1u } * Width + 1u };

		for (uint32_t x{ 0u }; x < SamplesPerSide; ++x)
		{
			pRow[x] = (pGround[x] != 0u) ? static_cast<float>(pHeights[x]) : std::numeric_limits<float>::quiet_NaN();
		}
	}

	for (uint32_t i{ 0u }; i < node.givenEdges.size(); ++i)
	{
		Math::UVec2 const sample{ GetAlong(static_cast<ESide>(i / SamplesPerSide), i % SamplesPerSide, QuadsPerTile) };

		if (hasGround[sample.y * SamplesPerSide + sample.x] != 0u)
		{
			heights[(sample.y + 1u) * Width + sample.x + 1u] = static_cast<float>(node.givenEdges[i]);
		}
	}

	for (uint32_t i{ 0u }; i < SNodeRing::NumSamples; ++i)
	{
		uint32_t const                          along{ i % SamplesPerSide };
		std::array<uint32_t, NumSides> const    places{ (along + 1u) * Width, (along + 1u) * Width + Width - 1u, along + 1u, (Width - 1u) * Width + along + 1u };

		if ((ring.hasGround[i / 32u] & (1u << (i % 32u))) != 0u)
		{
			heights[places[i / SamplesPerSide]] = static_cast<float>(ring.heights[i]);
		}
	}

	// Over the two quads on either side, or the one that is there; without a branch, so that several samples are worked out at once.
	auto const findRise = [](float const least, float const middle, float const most)
	{
		float const from{ std::isnan(least) ? middle : least };
		float const to{ std::isnan(most) ? middle : most };
		float const share{ (std::isnan(least) || std::isnan(most)) ? 1.0f : 0.5f };

		return std::isnan(middle) ? 0.0f : share * (to - from);
	};

	auto const pack = [](float const part)
	{
		constexpr float Whole{ static_cast<float>(std::numeric_limits<int8_t>::max()) };

		return static_cast<int8_t>(static_cast<int32_t>(part * Whole + std::copysign(0.5f, part)));
	};

	node.normals.resize(SamplesPerTile);

	for (uint32_t row{ 0u }; row < SamplesPerSide; ++row)
	{
		float const* const   pBelow{ heights.data() + size_t{ row } * Width + 1u };
		float const* const   pRow{ pBelow + Width };
		float const* const   pAbove{ pRow + Width };
		SPackedNormal* const pNormals{ node.normals.data() + size_t{ row } * SamplesPerSide };

		for (uint32_t x{ 0u }; x < SamplesPerSide; ++x)
		{
			float const riseX{ slopeOfStep * findRise(pRow[static_cast<int32_t>(x) - 1], pRow[x], pRow[x + 1u]) };
			float const riseZ{ slopeOfStep * findRise(pBelow[x], pRow[x], pAbove[x]) };
			float const scale{ -1.0f / std::sqrt(riseX * riseX + 1.0f + riseZ * riseZ) };

			pNormals[x] = SPackedNormal{ .x = pack(riseX * scale), .z = pack(riseZ * scale) };
		}
	}

	// A coarser level's ground closes small holes, and is shaded by these samples.
	SpreadOverHoles(node.tile, [&node](uint32_t const from, uint32_t const to) { node.normals[to] = node.normals[from]; });
}

//////////////////////////////////////////////////////////////////////////
std::string DescribeScale(float const spacing, float const heightOffset, float const heightStep)
{
	return std::format("{} m between samples and {} m between heights from {} m on are no scale", spacing, heightStep, heightOffset);
}

// False where the job that this is asked in was cancelled, and any of them may have been left out.
//////////////////////////////////////////////////////////////////////////
bool ForEach(std::span<uint32_t const> const nodes, auto const& work)
{
	Threading::ParallelFor(0u, static_cast<uint32_t>(nodes.size()), [&](uint32_t const i) { work(nodes[i]); }, NodesPerJob);

	return !Threading::IsCurrentJobCancelled();
}

//////////////////////////////////////////////////////////////////////////
void KeepOnce(std::vector<uint32_t>& nodes)
{
	std::ranges::sort(nodes);
	nodes.erase(std::ranges::unique(nodes).begin(), nodes.end());
}

// The corners of a quad, whose two triangles meet from its most x to its most z: the grid it is drawn on has them so.
struct SQuad final
{
	double least{ 0.0 };
	double mostX{ 0.0 };
	double mostZ{ 0.0 };
	double most{ 0.0 };
};

//////////////////////////////////////////////////////////////////////////
SQuad GetQuad(STile const& tile, uint32_t const x, uint32_t const z)
{
	return SQuad{ .least = static_cast<double>(GetSample(tile, x, z)),
		          .mostX = static_cast<double>(GetSample(tile, x + 1u, z)),
		          .mostZ = static_cast<double>(GetSample(tile, x, z + 1u)),
		          .most  = static_cast<double>(GetSample(tile, x + 1u, z + 1u)) };
}

// Of one of a quad's triangles, over the whole of it.
struct SSlope final
{
	double least{ 0.0 };
	double alongX{ 0.0 };
	double alongZ{ 0.0 };
};

//////////////////////////////////////////////////////////////////////////
double GetSampleOn(SSlope const& slope, Math::DVec2 const& within)
{
	return slope.least + slope.alongX * within.x + slope.alongZ * within.y;
}

//////////////////////////////////////////////////////////////////////////
SSlope GetSlope(SQuad const& quad, bool const isFurther)
{
	SSlope slope{ .least = quad.least, .alongX = quad.mostX - quad.least, .alongZ = quad.mostZ - quad.least };

	if (isFurther)
	{
		slope.alongX = quad.most - quad.mostZ;
		slope.alongZ = quad.most - quad.mostX;
		slope.least  = quad.most - slope.alongX - slope.alongZ;
	}

	return slope;
}

struct SSpan final
{
	double enter{ 0.0 };
	double leave{ 0.0 };  // before enter where it is empty
};

// What of a ray lies between two places on an axis.
//////////////////////////////////////////////////////////////////////////
SSpan Clip(SSpan const& span, double const origin, double const direction, double const least, double const most)
{
	SSpan clipped{ span };

	if (direction != 0.0)
	{
		double const first{ (least - origin) / direction };
		double const second{ (most - origin) / direction };

		clipped.enter = Math::Max(clipped.enter, Math::Min(first, second));
		clipped.leave = Math::Min(clipped.leave, Math::Max(first, second));
	}
	else if (origin < least || origin > most)
	{
		clipped = SSpan{ .enter = 0.0, .leave = -1.0 };
	}

	return clipped;
}
} // namespace

// Those the ray reaches first come first and, of these, those it leaves first: through a corner it touches two tiles in a single point,
// and walked last they would hide from the next on which side of the ground it was.
struct SOnTheWay final
{
	double   enter{ 0.0 };
	double   leave{ 0.0 };
	uint32_t node{ InvalidIndex };

	auto operator<=>(SOnTheWay const&) const = default;
};

// A ray on its way: x and z in steps of the terrain, y in its samples' values.
struct SRayWalk final
{
	Math::DVec3            origin{ 0.0 };
	Math::DVec3            direction{ 0.0 };
	SSpan                  span{};
	bool                   isSideKnown{ false };  // whether the quad before said on which side of the ground the ray is
	bool                   isAbove{ false };
	double                 left{ 0.0 };           // where the ray left the quad before
	std::optional<SRayHit> hit;
};

namespace
{
//////////////////////////////////////////////////////////////////////////
double GetHeightAt(SRayWalk const& walk, double const distance)
{
	return walk.origin.y + distance * walk.direction.y;
}

//////////////////////////////////////////////////////////////////////////
Math::DVec2 GetPlaceAt(SRayWalk const& walk, double const distance)
{
	return Math::DVec2{ walk.origin.x + distance * walk.direction.x, walk.origin.z + distance * walk.direction.z };
}

// What of the ray lies over a tile.
//////////////////////////////////////////////////////////////////////////
SSpan GetSpanOver(SRayWalk const& walk, STile const& tile)
{
	double const      size{ static_cast<double>(QuadsPerTile << tile.level) };
	Math::DVec2 const least{ Math::DVec2{ tile.place } * size };

	return Clip(Clip(walk.span, walk.origin.x, walk.direction.x, least.x, least.x + size), walk.origin.z, walk.direction.z, least.y, least.y + size);
}

// Of a patch's rows of samples, whose least and most the compiler finds several of at once.
//////////////////////////////////////////////////////////////////////////
SPatch FindPatch(STile const& tile, uint32_t const column, uint32_t const row)
{
	static_assert(QuadsPerPatch == 32u);

	auto const holesInRow = [&](uint32_t const z) { return tile.holes.empty() ? 0u : tile.holes[(row * QuadsPerPatch + z) * HoleWordsPerRow + column]; };

	SPatch   patch{};
	uint32_t anyHole{ 0u };
	uint32_t everyHole{ ~0u };

	for (uint32_t z{ 0u }; z < QuadsPerPatch; ++z)
	{
		anyHole   |= holesInRow(z);
		everyHole &= holesInRow(z);
	}

	uint32_t lowest{ NoGround };
	uint32_t highest{ 0u };

	for (uint32_t z{ 0u }; z <= QuadsPerPatch; ++z)
	{
		uint16_t const* const pSamples{ tile.heights.data() + size_t{ row * QuadsPerPatch + z } * SamplesPerSide + column * QuadsPerPatch };

		if (anyHole == 0u)
		{
			for (uint32_t x{ 0u }; x <= QuadsPerPatch; ++x)
			{
				lowest  = Math::Min(lowest, uint32_t{ pSamples[x] });
				highest = Math::Max(highest, uint32_t{ pSamples[x] });
			}
		}
		else
		{
			// Whether a quad with ground has the sample at its least x, and at its most.
			uint32_t const withGround{ ((z < QuadsPerPatch) ? ~holesInRow(z) : 0u) | ((z > 0u) ? ~holesInRow(z - 1u) : 0u) };

			for (uint32_t x{ 0u }; x <= QuadsPerPatch; ++x)
			{
				bool const isOfGround{ (((uint64_t{ withGround } | (uint64_t{ withGround } << 1u)) >> x) & 1u) != 0u };

				lowest  = isOfGround ? Math::Min(lowest, uint32_t{ pSamples[x] }) : lowest;
				highest = isOfGround ? Math::Max(highest, uint32_t{ pSamples[x] }) : highest;
			}
		}
	}

	patch.lowest   = static_cast<uint16_t>(lowest);
	patch.highest  = static_cast<uint16_t>(highest);
	patch.hasHoles = anyHole != 0u;
	patch.isEmpty  = everyHole == ~0u;

	return patch;
}

// Of ground a bit each, of the samples of a patch.
//////////////////////////////////////////////////////////////////////////
uint32_t FindKinds(STile const& tile, uint32_t const column, uint32_t const row)
{
	uint32_t kinds{ tile.kinds.empty() ? 1u : 0u };
	uint32_t last{ InvalidIndex };  // that was looked at: they lie side by side in the same form

	for (uint32_t z{ row * QuadsPerPatch }; z <= (row + 1u) * QuadsPerPatch && !tile.kinds.empty(); ++z)
	{
		for (uint32_t x{ column * QuadsPerPatch }; x <= (column + 1u) * QuadsPerPatch; ++x)
		{
			uint16_t const sample{ tile.kinds[size_t{ z } * SamplesPerSide + x] };

			if (sample != last)
			{
				SKinds const of{ UnpackKinds(sample) };

				kinds |= (1u << of.first) | ((of.share > 0u) ? (1u << of.second) : 0u);
				last   = sample;
			}
		}
	}

	return kinds;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
bool CHeightField::ForEachByLevel(std::span<uint32_t const> const nodes, auto const& work) const
{
	bool isWhole{ true };

	for (size_t first{ 0u }; isWhole && first < nodes.size();)
	{
		uint32_t const level{ m_nodes[nodes[first]]->tile.level };
		size_t const   last{ static_cast<size_t>(std::ranges::lower_bound(nodes, m_pLayout->levelStarts[level + 1u]) - nodes.begin()) };

		isWhole = ForEach(nodes.subspan(first, last - first), work);
		first   = last;
	}

	return isWhole;
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CHeightField::Initialize(STerrainData&& data)
{
	std::expected<void, std::string> result;

	std::vector<std::shared_ptr<SNode>> given;

	if (TakeScale(data.spacing, data.heightOffset, data.heightStep))
	{
		result = AddTiles(data.tiles, true, given)
		             .and_then([this, &given] { return MakeTree(std::move(given)); })
		             .and_then([this] { return FillParents(); })
		             .and_then([this] { return CheckSizes(); })
		             .and_then([this]
		             {
			             std::vector<uint32_t> leaves;

			             for (uint32_t index{ 0u }; index < m_nodes.size(); ++index)
			             {
				             if (m_nodes[index]->isLeaf)
				             {
					             leaves.emplace_back(index);
				             }
			             }

			             return CheckEdges(leaves);
		             });
	}
	else
	{
		result = std::unexpected{ DescribeScale(data.spacing, data.heightOffset, data.heightStep) };
	}

	if (result.has_value())
	{
		// Of the ground as it was given: a straightened edge would lean on the normals beside it.
		std::vector<uint32_t> nodes(m_nodes.size());
		std::iota(nodes.begin(), nodes.end(), 0u);

		// The heights of a coarser one go by the finer ones'.
		bool const isWhole{ ForEach(nodes, [this](uint32_t const index) { FindNormals(*m_nodes[index]); })
			                && ForEach(nodes, [this](uint32_t const index) { StraightenEdges(*m_nodes[index]); })
			                && ForEachByLevel(nodes, [this](uint32_t const index)
			                {
				                FindHeights(*m_nodes[index]);
				                FindError(*m_nodes[index]);
				                FindGaps(*m_nodes[index]);
			                }) };

		if (isWhole)
		{
			FindBounds();
		}
		else
		{
			result = std::unexpected{ std::string{ CalledOff } };
		}
	}

	if (!result.has_value())
	{
		// Refused, it is no ground, and not half of one.
		Clear();
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CHeightField::Initialize(STerrainIndex const& index)
{
	std::expected<void, std::string>    result;
	std::vector<std::shared_ptr<SNode>> given;
	std::vector<STile>                  tiles;

	for (STerrainIndex::SEntry const& entry : index.nodes)
	{
		if (entry.isLeaf)
		{
			STile& tile{ tiles.emplace_back() };
			tile.place = entry.place;
			tile.level = entry.level;
		}
	}

	if (TakeScale(index.spacing, index.heightOffset, index.heightStep))
	{
		result = AddTiles(tiles, false, given)
		             .and_then([this, &given] { return MakeTree(std::move(given)); })
		             .and_then([this] { return CheckSizes(); });
	}
	else
	{
		result = std::unexpected{ DescribeScale(index.spacing, index.heightOffset, index.heightStep) };
	}

	auto const isEntry = [this, &index](uint32_t const i)
	{
		STerrainIndex::SEntry const& entry{ index.nodes[i] };
		SNode const&                 node{ *m_nodes[i] };

		return entry.place == node.tile.place && entry.level == node.tile.level && entry.isLeaf == node.isLeaf && entry.error >= 0.0f && Math::IsFinite(entry.error);
	};

	if (result.has_value() && (m_nodes.size() != index.nodes.size() || (!index.contents.empty() && index.contents.size() != index.nodes.size()) || !std::ranges::all_of(std::views::iota(0u, m_nodes.size()), isEntry)))
	{
		result = std::unexpected{ "its nodes are not those that its tiles make" };
	}

	if (result.has_value())
	{
		for (uint32_t i{ 0u }; i < m_nodes.size(); ++i)
		{
			m_nodes[i]->lowest  = index.nodes[i].lowest;
			m_nodes[i]->highest = index.nodes[i].highest;
			m_nodes[i]->error   = index.nodes[i].error;
			m_nodes[i]->patches.fill(SPatch{ .lowest = index.nodes[i].lowest, .highest = index.nodes[i].highest, .hasHoles = false, .isEmpty = false });
			m_nodes[i]->edition = index.contents.empty() ? m_nodes[i]->edition : (index.contents[i] | OfContent);
		}

		FindBounds();
	}
	else
	{
		Clear();
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CHeightField::Initialize(STerrainIndex const& index, CHeightField const& known)
{
	return Initialize(index).and_then([this, &known]() -> std::expected<void, std::string>
	{
		std::expected<void, std::string> result;

		if (HasSameTiles(known))
		{
			for (uint32_t i{ 0u }; i < m_nodes.size(); ++i)
			{
				m_nodes[i]->edition = known.m_nodes[i]->edition;
			}
		}
		else
		{
			Clear();
			result = std::unexpected{ "it is cut into other tiles, or has its heights at another scale" };
		}

		return result;
	});
}

//////////////////////////////////////////////////////////////////////////
STerrainIndex CHeightField::GetIndex() const
{
	STerrainIndex index{ .spacing = m_spacing, .heightOffset = m_heightOffset, .heightStep = m_heightStep, .nodes = {}, .contents = {} };
	index.nodes.reserve(m_nodes.size());

	for (SNode const& node : GetNodes())
	{
		index.nodes.emplace_back(node.tile.place, node.tile.level, node.isLeaf, node.lowest, node.highest, node.error);
	}

	return index;
}

//////////////////////////////////////////////////////////////////////////
bool CHeightField::TakeScale(float const spacing, float const heightOffset, float const heightStep)
{
	m_spacing      = spacing;
	m_heightOffset = heightOffset;
	m_heightStep   = heightStep;

	// What a float still tells apart, and a slope that has a normal.
	return m_spacing >= MinSpacing && m_spacing <= MaxSpacing && Math::Abs(m_heightOffset) <= MaxHeight && m_heightStep > 0.0f
	    && m_heightStep * static_cast<float>(std::numeric_limits<uint16_t>::max()) <= MaxHeight;
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::Clear()
{
	m_nodes     = {};
	m_pLayout   = nullptr;
	m_numLevels = 0u;
	m_bounds    = {};
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CHeightField::AddTiles(std::vector<STile>& tiles, bool const hasSamples, std::vector<std::shared_ptr<SNode>>& outNodes)
{
	std::expected<void, std::string> result;

	if (tiles.empty())
	{
		result = std::unexpected{ "it has no tile" };
	}

	std::ranges::sort(tiles, {}, GetOrder);

	for (STile& tile : tiles)
	{
		bool const isWhole{ !hasSamples || IsWhole(tile) };
		bool const isNear{ tile.level <= MaxLevel
			               && std::ranges::all_of(std::array{ tile.place.x, tile.place.y }, [level = tile.level](int32_t const place)
			               {
				               int64_t const steps{ static_cast<int64_t>(QuadsPerTile) << level };

				               return place * steps >= -MaxSteps && (place + int64_t{ 1 }) * steps <= MaxSteps;
			               }) };

		if (!isWhole || !isNear)
		{
			result = std::unexpected{ std::format("the tile at {}, {} of level {} {}", tile.place.x, tile.place.y, tile.level,
			                                      isWhole ? "is too far out or too coarse" : "has not the samples of one") };
			break;
		}

		if (!outNodes.empty() && GetOrder(outNodes.back()->tile) == GetOrder(tile))
		{
			result = std::unexpected{ std::format("two tiles are at {}, {} of level {}", tile.place.x, tile.place.y, tile.level) };
			break;
		}

		SNode& node{ *outNodes.emplace_back(std::make_shared<SNode>()) };
		node.tile   = std::move(tile);
		node.isLeaf = true;
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CHeightField::MakeTree(std::vector<std::shared_ptr<SNode>>&& tiles)
{
	std::expected<void, std::string>    result;
	std::vector<std::shared_ptr<SNode>> nodes;
	auto                                pLayout{ std::make_shared<SLayout>() };
	uint32_t const                      coarsestTile{ tiles.back()->tile.level };
	auto                                next{ tiles.begin() };
	std::vector<Math::IVec2>            places;  // of this level's that lie over ones of the level before

	m_numLevels = 0u;

	for (bool isDone{ false }; !isDone && result.has_value(); ++m_numLevels)
	{
		uint32_t const level{ m_numLevels };
		uint32_t const start{ static_cast<uint32_t>(nodes.size()) };

		pLayout->levelStarts.emplace_back(start);

		for (Math::IVec2 const& place : places)
		{
			SNode& node{ *nodes.emplace_back(std::make_shared<SNode>()) };
			node.tile.place = place;
			node.tile.level = level;
		}

		for (; next != tiles.end() && (*next)->tile.level == level; ++next)
		{
			nodes.emplace_back(std::move(*next));
		}

		std::span const ofLevel{ std::span{ nodes }.subspan(start) };
		auto const      orderOf = [](std::shared_ptr<SNode> const& pNode) { return GetOrder(pNode->tile); };
		std::ranges::sort(ofLevel, {}, orderOf);

		auto const twice{ std::ranges::adjacent_find(ofLevel, {}, orderOf) };

		if (twice != ofLevel.end())
		{
			result = std::unexpected{ std::format("finer tiles lie on the one at {}, {} of level {}", (*twice)->tile.place.x, (*twice)->tile.place.y, level) };
		}
		else if (nodes.size() > MaxNodes)
		{
			result = std::unexpected{ std::format("with its coarser levels it takes more than {} tiles", MaxNodes) };
		}

		places.clear();

		for (std::shared_ptr<SNode> const& pNode : ofLevel)
		{
			places.emplace_back(GetParentPlace(pNode->tile.place));
		}

		std::ranges::sort(places, {}, [](Math::IVec2 const& place) { return std::pair{ place.y, place.x }; });
		places.erase(std::ranges::unique(places).begin(), places.end());

		isDone = level >= coarsestTile && ofLevel.size() <= MaxCoarsestNodes;
	}

	pLayout->levelStarts.emplace_back(static_cast<uint32_t>(nodes.size()));

	if (result.has_value())
	{
		m_nodes = CNodeList{ nodes };
		FindLayout(*pLayout);
		m_pLayout = std::move(pLayout);

		for (uint32_t index{ 0u }; index < m_nodes.size(); ++index)
		{
			SNode& node{ *m_nodes[index] };

			if (node.tile.level + 1u < m_numLevels)
			{
				node.parent = FindNode(node.tile.level + 1u, GetParentPlace(node.tile.place));

				uint32_t const child{ static_cast<uint32_t>((node.tile.place.x & 1) + 2 * (node.tile.place.y & 1)) };
				m_nodes[node.parent]->children[child] = index;
			}
		}

		uint64_t const edition{ ++gNumEditions };

		for (uint32_t index{ 0u }; index < m_nodes.size(); ++index)
		{
			m_nodes[index]->edition = edition;
		}
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CHeightField::FillParents()
{
	std::expected<void, std::string> result;
	std::vector<uint32_t>            all(m_nodes.size());
	std::iota(all.begin(), all.end(), 0u);

	bool const isWhole{ ForEachByLevel(all, [this](uint32_t const index)
	{
		SNode& node{ *m_nodes[index] };

		if (node.isLeaf)
		{
			FillHoles(node.tile);
		}
		else
		{
			FillParent(node);
		}
	}) };

	if (!isWhole)
	{
		result = std::unexpected{ std::string{ CalledOff } };
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::FindLayout(SLayout& layout) const
{
	uint32_t const numNodes{ m_nodes.size() };

	layout.places.resize(numNodes);
	layout.isLeaf.resize(numNodes);
	layout.coarserBesides.resize(numNodes);
	layout.least = Math::DVec2{ std::numeric_limits<double>::max() };
	layout.most  = Math::DVec2{ std::numeric_limits<double>::lowest() };

	for (uint32_t index{ 0u }; index < numNodes; ++index)
	{
		SNode const& node{ *m_nodes[index] };

		layout.places[index] = node.tile.place;
		layout.isLeaf[index] = node.isLeaf ? 1u : 0u;

		if (node.isLeaf)
		{
			double const size{ static_cast<double>(QuadsPerTile << node.tile.level) };

			layout.least = glm::min(layout.least, Math::DVec2{ node.tile.place } * size);
			layout.most  = glm::max(layout.most, Math::DVec2{ node.tile.place + 1 } * size);
		}
	}

	Threading::ParallelFor(0u, numNodes, [&](uint32_t const index)
	{
		uint32_t const level{ m_nodes[index]->tile.level + 1u };

		for (uint32_t side{ 0u }; side < NumSides; ++side)
		{
			layout.coarserBesides[index][side] = (level < m_numLevels) ? FindNodeIn(layout, level, GetParentPlace(layout.places[index] + Beyond[side])) : InvalidIndex;
		}
	}, CNodeList::NodesPerChunk);
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::FillParent(SNode& node) const
{
	node.tile.heights.resize(SamplesPerTile);

	bool const isWhole{ std::ranges::all_of(node.children, [this](uint32_t const child) { return child != InvalidIndex && m_nodes[child]->tile.holes.empty(); }) };

	std::vector<uint8_t> hasHeight(isWhole ? 0u : SamplesPerTile);

	for (uint32_t child{ 0u }; child < node.children.size(); ++child)
	{
		if (node.children[child] != InvalidIndex)
		{
			STile const&               finer{ m_nodes[node.children[child]]->tile };
			std::vector<uint8_t> const hasGround{ isWhole ? std::vector<uint8_t>{} : FindGround(finer) };

			node.tile.kinds.resize(finer.kinds.empty() ? node.tile.kinds.size() : SamplesPerTile, uint16_t{ 0u });

			for (uint32_t z{ 0u }; z <= HalfTile; ++z)
			{
				uint32_t const first{ (HalfTile * (child >> 1u) + z) * SamplesPerSide + HalfTile * (child & 1u) };
				uint32_t const from{ 2u * z * SamplesPerSide };

				for (uint32_t x{ 0u }; x <= HalfTile; ++x)
				{
					if (isWhole || hasGround[from + 2u * x] != 0u)
					{
						node.tile.heights[first + x] = finer.heights[from + 2u * x];

						if (!isWhole)
						{
							hasHeight[first + x] = 1u;
						}

						if (!node.tile.kinds.empty())
						{
							node.tile.kinds[first + x] = GetKinds(finer, from + 2u * x);
						}
					}
				}
			}
		}
	}

	std::array<std::vector<uint8_t>, 4> isMissing{};

	for (uint32_t child{ 0u }; child < node.children.size() && !isWhole; ++child)
	{
		isMissing[child] = (node.children[child] != InvalidIndex) ? FindMissing(m_nodes[node.children[child]]->tile)
		                                                          : std::vector<uint8_t>(size_t{ QuadsPerTile } * QuadsPerTile, uint8_t{ 1u });
	}

	for (uint32_t z{ 0u }; z < QuadsPerTile && !isWhole; ++z)
	{
		for (uint32_t x{ 0u }; x < QuadsPerTile; ++x)
		{
			std::vector<uint8_t> const& isFinerMissing{ isMissing[x / HalfTile + 2u * (z / HalfTile)] };
			uint32_t const              corner{ z * SamplesPerSide + x };
			uint32_t const              finer{ 2u * (z % HalfTile) * QuadsPerTile + 2u * (x % HalfTile) };
			uint32_t const              numMissing{ uint32_t{ isFinerMissing[finer] } + isFinerMissing[finer + 1u] + isFinerMissing[finer + QuadsPerTile]
				                                    + isFinerMissing[finer + QuadsPerTile + 1u] };

			bool const hasCorners{ (hasHeight[corner] & hasHeight[corner + 1u] & hasHeight[corner + SamplesPerSide] & hasHeight[corner + SamplesPerSide + 1u]) != 0u };

			if (numMissing >= 2u || !hasCorners)
			{
				AddHole(node.tile, x, z);
			}
		}
	}

	FillHoles(node.tile);
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CHeightField::CheckSizes()
{
	std::expected<void, std::string> result;

	for (uint32_t index{ 0u }; index < m_nodes.size(); ++index)
	{
		SNode& node{ *m_nodes[index] };

		for (uint32_t side{ 0u }; side < NumSides && result.has_value(); ++side)
		{
			Math::IVec2 place{ node.tile.place + Beyond[side] };
			uint32_t    level{ node.tile.level };
			uint32_t    beside{ FindNode(level, place) };

			while (beside == InvalidIndex && level + 1u < m_numLevels)
			{
				place = GetParentPlace(place);
				++level;
				beside = FindNode(level, place);
			}

			bool const isCoarser{ beside != InvalidIndex && m_nodes[beside]->isLeaf && level > node.tile.level };

			if (isCoarser && level == node.tile.level + 1u)
			{
				node.coarserSides |= 1u << side;
			}
			else if (isCoarser && node.isLeaf)
			{
				result = std::unexpected{ std::format("the tile at {}, {} of level {} lies beside one of level {}", node.tile.place.x, node.tile.place.y,
				                                      node.tile.level, level) };
			}
		}
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::FindTouching(STile const& tile, std::vector<uint32_t>& outLeaves) const
{
	std::vector<uint32_t> toLookAt;

	for (uint32_t root{ GetFirstRoot() }; root < m_nodes.size(); ++root)
	{
		toLookAt.emplace_back(root);
	}

	while (!toLookAt.empty())
	{
		uint32_t const index{ toLookAt.back() };
		SNode const&   node{ *m_nodes[index] };
		toLookAt.pop_back();

		if (DoTouch(node.tile, tile))
		{
			if (node.isLeaf)
			{
				outLeaves.emplace_back(index);
			}

			std::ranges::copy_if(node.children, std::back_inserter(toLookAt), [](uint32_t const child) { return child != InvalidIndex; });
		}
	}
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CHeightField::CheckEdges(std::span<uint32_t const> const leaves) const
{
	std::vector<uint32_t> differing(leaves.size(), InvalidIndex);

	// Of a job that is called off it leaves some out, and refuses nothing: the passes after it do.
	Threading::ParallelFor(0u, static_cast<uint32_t>(leaves.size()), [&](uint32_t const i)
	{
		STile const&          tile{ m_nodes[leaves[i]]->tile };
		std::vector<uint32_t> touching;
		FindTouching(tile, touching);

		auto const other{ std::ranges::find_if(touching, [&](uint32_t const index) { return index != leaves[i] && !DoAgree(tile, m_nodes[index]->tile); }) };
		differing[i] = (other != touching.end()) ? *other : InvalidIndex;
	}, NodesPerJob);

	std::expected<void, std::string> result;
	auto const                       found{ std::ranges::find_if(differing, [](uint32_t const index) { return index != InvalidIndex; }) };

	if (found != differing.end())
	{
		STile const& one{ m_nodes[leaves[static_cast<size_t>(found - differing.begin())]]->tile };
		STile const& other{ m_nodes[*found]->tile };

		result = std::unexpected{ std::format("the tiles at {}, {} of level {} and {}, {} of level {} differ where they meet", one.place.x, one.place.y, one.level,
		                                      other.place.x, other.place.y, other.level) };
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::StraightenEdges(SNode& node) const
{
	if (node.coarserSides != 0u && node.givenEdges.empty())
	{
		KeepGivenEdges(node);
	}

	for (uint32_t side{ 0u }; side < NumSides; ++side)
	{
		if ((node.coarserSides & (1u << side)) != 0u)
		{
			auto const sampleAt = [&node, side](uint32_t const along) -> uint16_t&
			{
				Math::UVec2 const sample{ GetAlong(static_cast<ESide>(side), along, QuadsPerTile) };

				return node.tile.heights[sample.y * SamplesPerSide + sample.x];
			};

			Math::IVec2 const place{ GetParentPlace(node.tile.place + Beyond[side]) };
			STile const&      coarser{ m_nodes[FindNode(node.tile.level + 1u, place)]->tile };
			Math::IVec2 const first{ (node.tile.place - 2 * place) * static_cast<int32_t>(QuadsPerTile) };

			// Where a hole of this tile ends the coarser one alone may have the ground's height.
			auto const findShared = [&](uint32_t const along)
			{
				Math::UVec2 const sample{ (first + Math::IVec2{ GetAlong(static_cast<ESide>(side), along, QuadsPerTile) }) / 2 };

				return HasGroundAt(coarser, sample.x, sample.y) ? GetSample(coarser, sample.x, sample.y) : sampleAt(along);
			};

			for (uint32_t along{ 1u }; along < QuadsPerTile; along += 2u)
			{
				sampleAt(along) = std::midpoint(findShared(along - 1u), findShared(along + 1u));
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::FindHeights(SNode& node) const
{
	node.lowest  = NoGround;
	node.highest = 0u;

	for (uint32_t index{ 0u }; index < PatchesPerTile; ++index)
	{
		SPatch&        patch{ node.patches[index] };
		uint32_t const column{ index % PatchesPerSide };
		uint32_t const row{ index / PatchesPerSide };

		patch       = FindPatch(node.tile, column, row);
		patch.kinds = FindKinds(node.tile, column, row);

		constexpr uint32_t Half{ PatchesPerSide / 2u };
		static_assert(PatchesPerSide % 2u == 0u, "a quarter of a node has whole patches of its child's under each of its own");

		uint32_t const child{ node.children[row / Half * 2u + column / Half] };

		for (uint32_t part{ 0u }; child != InvalidIndex && part < 4u; ++part)
		{
			patch.kinds |= m_nodes[child]->patches[size_t{ row % Half * 2u + part / 2u } * PatchesPerSide + column % Half * 2u + part % 2u].kinds;
		}

		node.lowest  = Math::Min(node.lowest, patch.lowest);
		node.highest = Math::Max(node.highest, patch.highest);
	}

	// Of every second sample alone it would miss the peaks between them.
	for (uint32_t const child : node.children)
	{
		if (child != InvalidIndex)
		{
			node.lowest  = Math::Min(node.lowest, m_nodes[child]->lowest);
			node.highest = Math::Max(node.highest, m_nodes[child]->highest);
		}
	}
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::FindBounds()
{
	uint16_t lowest{ NoGround };
	uint16_t highest{ 0u };

	for (uint32_t root{ GetFirstRoot() }; root < m_nodes.size(); ++root)
	{
		lowest  = Math::Min(lowest, m_nodes[root]->lowest);
		highest = Math::Max(highest, m_nodes[root]->highest);
	}

	// A terrain of holes alone has no height, and a box all the same.
	lowest = Math::Min(lowest, highest);

	Math::DVec2 const least{ m_pLayout->least * static_cast<double>(m_spacing) };
	Math::DVec2 const most{ m_pLayout->most * static_cast<double>(m_spacing) };

	m_bounds = Math::CAABB{ Math::Vec3{ static_cast<float>(least.x), GetHeightOf(lowest), static_cast<float>(least.y) },
		                    Math::Vec3{ static_cast<float>(most.x), GetHeightOf(highest), static_cast<float>(most.y) } };
}

//////////////////////////////////////////////////////////////////////////
// Level by level, so a bound and not the error itself: that of a node's child, and how far the child lies from the node at most. The finer
// triangles cut the coarser ones along their edges, so the two are furthest apart at a finer sample.
void CHeightField::FindError(SNode& node) const
{
	node.error = 0.0f;

	for (uint32_t child{ 0u }; child < node.children.size(); ++child)
	{
		if (node.children[child] != InvalidIndex)
		{
			SNode const& finer{ *m_nodes[node.children[child]] };
			int32_t      furthest{ 0 };  // twice, in steps of the heights

			std::vector<uint8_t> const hasGround{ finer.tile.holes.empty() ? std::vector<uint8_t>{} : FindGround(finer.tile) };

			for (uint32_t z{ 0u }; z < SamplesPerSide; ++z)
			{
				// Between two samples of the node: along x, along z or along the edge where a quad's triangles meet.
				size_t const          first{ (size_t{ HalfTile } * (child >> 1u) + z / 2u) * SamplesPerSide + HalfTile * (child & 1u) };
				uint16_t const* const pLeast{ node.tile.heights.data() + first };
				uint16_t const* const pMost{ pLeast + size_t{ z % 2u } * SamplesPerSide };
				uint16_t const* const pFiner{ finer.tile.heights.data() + size_t{ z } * SamplesPerSide };

				auto const awayAt = [=](uint32_t const x)
				{
					return Math::Abs(static_cast<int32_t>(pLeast[x / 2u + x % 2u]) + static_cast<int32_t>(pMost[x / 2u]) - 2 * static_cast<int32_t>(pFiner[x]));
				};

				if (!hasGround.empty())
				{
					for (uint32_t x{ 0u }; x < SamplesPerSide; ++x)
					{
						furthest = (hasGround[size_t{ z } * SamplesPerSide + x] != 0u) ? Math::Max(furthest, awayAt(x)) : furthest;
					}
				}
				else
				{
					// By twos, which the compiler works out several of at once.
					for (uint32_t half{ 0u }; half < HalfTile; ++half)
					{
						furthest = Math::Max(furthest, Math::Max(awayAt(2u * half), awayAt(2u * half + 1u)));
					}

					furthest = Math::Max(furthest, awayAt(QuadsPerTile));
				}
			}

			node.error = Math::Max(node.error, finer.error + 0.5f * static_cast<float>(furthest) * m_heightStep);
		}
	}
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::FindGaps(SNode& node) const
{
	if (!node.isLeaf)
	{
		auto pGaps{ std::make_shared<SLevelGaps>(MakeEmptyGaps()) };

		for (uint32_t child{ 0u }; child < node.children.size(); ++child)
		{
			if (node.children[child] != InvalidIndex)
			{
				SNode const& finer{ *m_nodes[node.children[child]] };
				FindLevelGaps(node.tile, child, finer.tile, finer.pGaps.get(), STileRows{ .first = 0u, .end = QuadsPerTile }, *pGaps);
			}
		}

		node.pGaps = std::move(pGaps);
	}
}

//////////////////////////////////////////////////////////////////////////
// A child has its quarter of the node to itself, and what changed in neither stays.
void CHeightField::UpdateGaps(CHeightField const& before, uint32_t const index, std::span<uint8_t const> const isOwn, std::span<STileRows> const otherRows) const
{
	SNode&       node{ *m_nodes[index] };
	SNode const& old{ *before.m_nodes[index] };

	std::shared_ptr<SLevelGaps> pGaps;

	for (uint32_t i{ 0u }; i < node.children.size() && !node.isLeaf; ++i)
	{
		uint32_t const child{ node.children[i] };

		if (child != InvalidIndex)
		{
			STile const&    tile{ m_nodes[child]->tile };
			STileRows const coarser{ FindOtherRows(old.tile, node.tile, HalfTile * Math::UVec2{ i & 1u, i >> 1u }, HalfTile) };
			STileRows       rows{ JoinRows(STileRows{ .first = 2u * coarser.first, .end = 2u * coarser.end }, otherRows[child]) };

			rows = (isOwn[child] != 0u) ? JoinRows(rows, FindOtherRows(before.m_nodes[child]->tile, tile)) : rows;

			if (rows.HasAny())
			{
				pGaps            = (pGaps == nullptr) ? std::make_shared<SLevelGaps>(*old.pGaps) : std::move(pGaps);
				otherRows[index] = JoinRows(otherRows[index], FindLevelGaps(node.tile, i, tile, m_nodes[child]->pGaps.get(), rows, *pGaps));
			}
		}
	}

	node.pGaps = (pGaps != nullptr) ? std::move(pGaps) : old.pGaps;
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::FindRing(SNode const& node, SNodeRing& outRing) const
{
	for (uint32_t side{ 0u }; side < NumSides; ++side)
	{
		uint32_t const other{ FindNode(node.tile.level, node.tile.place + Beyond[side]) };

		for (uint32_t along{ 0u }; along < SamplesPerSide && other != InvalidIndex; ++along)
		{
			// One inside the side by which that one touches this.
			std::array<Math::UVec2, NumSides> const samples{ Math::UVec2{ QuadsPerTile - 1u, along }, Math::UVec2{ 1u, along }, Math::UVec2{ along, QuadsPerTile - 1u }, Math::UVec2{ along, 1u } };
			uint32_t const                          index{ side * SamplesPerSide + along };

			if (HasGroundAt(m_nodes[other]->tile, samples[side].x, samples[side].y))
			{
				outRing.heights[index]          = GetGiven(*m_nodes[other], samples[side]);
				outRing.hasGround[index / 32u] |= 1u << (index % 32u);
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::FindNormals(SNode& node) const
{
	SNodeRing ring;
	FindRing(node, ring);
	MakeNormals(node, ring, GetSlopeOfStep(node.tile.level));
}
//////////////////////////////////////////////////////////////////////////
STile CHeightField::GetTile(uint32_t const node) const
{
	SNode const& leaf{ *m_nodes[node] };
	TGE_ASSERT(leaf.isLeaf, "a coarser node of a terrain is no tile that was given");

	STile tile{ leaf.tile };

	for (uint32_t i{ 0u }; i < leaf.givenEdges.size(); ++i)
	{
		Math::UVec2 const sample{ GetAlong(static_cast<ESide>(i / SamplesPerSide), i % SamplesPerSide, QuadsPerTile) };
		tile.heights[sample.y * SamplesPerSide + sample.x] = leaf.givenEdges[i];
	}

	return tile;
}

//////////////////////////////////////////////////////////////////////////
STerrainData CHeightField::GetData() const
{
	STerrainData data{ .spacing = m_spacing, .heightOffset = m_heightOffset, .heightStep = m_heightStep, .tiles = {} };

	for (uint32_t index{ 0u }; index < m_nodes.size(); ++index)
	{
		if (m_nodes[index]->isLeaf)
		{
			data.tiles.emplace_back(GetTile(index));
		}
	}

	return data;
}

//////////////////////////////////////////////////////////////////////////
std::expected<std::shared_ptr<CHeightField const>, std::string> CHeightField::Edit(std::vector<STile>&& tiles) const
{
	auto edited{ std::make_shared<CHeightField>() };

	CopyTo(*edited);

	return edited->Replace(*this, tiles).transform([&edited] { return std::shared_ptr<CHeightField const>{ std::move(edited) }; });
}

//////////////////////////////////////////////////////////////////////////
bool CHeightField::HasGroundRound(uint32_t const leaf) const
{
	auto const isNodeThere = [this](uint32_t const node)
	{
		std::shared_ptr<SLevelGaps const> const& pGaps{ m_nodes[node]->pGaps };

		return HasSamples(*m_nodes[node]) && (pGaps == nullptr || !pGaps->highest.empty());
	};

	auto const isThere = [this, &isNodeThere](uint32_t const level, Math::IVec2 const& place)
	{
		uint32_t const node{ FindNode(level, place) };

		return node == InvalidIndex || isNodeThere(node);
	};

	auto const isAllThere = [&isThere](uint32_t const level, Math::IVec2 const& least, Math::IVec2 const& most)
	{
		bool isAll{ true };

		for (int32_t z{ least.y }; z <= most.y && isAll; ++z)
		{
			for (int32_t x{ least.x }; x <= most.x && isAll; ++x)
			{
				isAll = isThere(level, Math::IVec2{ x, z });
			}
		}

		return isAll;
	};

	STile const& tile{ m_nodes[leaf]->tile };

	// Tiles of half its size that touch it, whose samples and edges go by its own.
	bool isThereRound{ tile.level == 0u || isAllThere(tile.level - 1u, 2 * tile.place - 1, 2 * tile.place + 2) };

	for (uint32_t node{ leaf }; node != InvalidIndex && isThereRound; node = m_nodes[node]->parent)
	{
		STile const& over{ m_nodes[node]->tile };
		isThereRound = isAllThere(over.level, over.place - NodesRoundAnEdit, over.place + NodesRoundAnEdit);
	}

	// At a corner one of any other size may meet it, and has a sample in common.
	std::vector<uint32_t> touching;
	FindTouching(tile, touching);

	return isThereRound && std::ranges::all_of(touching, isNodeThere);
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CHeightField::Replace(CHeightField const& before, std::vector<STile>& tiles)
{
	std::expected<void, std::string> result;
	std::vector<uint8_t>             isOwn(m_nodes.size(), 0u);    // and no other field's, so that it may be changed
	std::vector<uint8_t>             isOther(m_nodes.size(), 0u);  // than it was, in its samples

	auto const own = [this, &isOwn](uint32_t const index) -> SNode&
	{
		if (isOwn[index] == 0u)
		{
			m_nodes.Replace(index, std::make_shared<SNode>(*m_nodes[index]));
			isOwn[index] = 1u;
		}

		return *m_nodes[index];
	};

	// One at its place, without its samples.
	auto const renew = [this, &isOwn, &isOther](uint32_t const index) -> SNode&
	{
		SNode const& old{ *m_nodes[index] };
		auto         fresh{ std::make_shared<SNode>() };

		fresh->tile.place   = old.tile.place;
		fresh->tile.level   = old.tile.level;
		fresh->children     = old.children;
		fresh->parent       = old.parent;
		fresh->coarserSides = old.coarserSides;
		fresh->isLeaf       = old.isLeaf;

		m_nodes.Replace(index, std::move(fresh));
		isOwn[index]   = 1u;
		isOther[index] = 1u;

		return *m_nodes[index];
	};

	std::vector<uint32_t> changed;

	for (STile& tile : tiles)
	{
		uint32_t const index{ (tile.level < m_numLevels) ? FindNode(tile.level, tile.place) : InvalidIndex };

		if (index != InvalidIndex && !HasGroundRound(index))
		{
			result = std::unexpected{ std::format("the ground round the tile at {}, {} of level {} is not all there", tile.place.x, tile.place.y, tile.level) };
			break;
		}

		if (index == InvalidIndex || !m_nodes[index]->isLeaf || isOwn[index] != 0u || !IsWhole(tile))
		{
			result = std::unexpected{ std::format("the tile at {}, {} of level {} is none that can take one's place", tile.place.x, tile.place.y, tile.level) };
			break;
		}

		renew(index).tile = std::move(tile);
		changed.emplace_back(index);
	}

	if (!ForEach(changed, [this](uint32_t const index) { FillHoles(m_nodes[index]->tile); }))
	{
		result = std::unexpected{ std::string{ CalledOff } };
	}

	result = result.and_then([&] { return CheckEdges(changed); });

	if (result.has_value())
	{
		std::vector<uint32_t> const over{ FindAllOver(changed) };
		std::ranges::for_each(over, renew);
		bool isWhole{ ForEachByLevel(over, [this](uint32_t const index) { FillParent(*m_nodes[index]); }) };

		std::vector<uint32_t> others{ changed };
		others.append_range(over);

		// Made before any work on them begins: one node's looks at others.
		auto const ownAll = [&own](std::span<uint32_t const> const nodes) { std::ranges::for_each(nodes, own); };

		std::vector<uint32_t> const leaning{ FindLeaning(before, others, isOther) };
		ownAll(leaning);
		isWhole = isWhole && ForEach(leaning, [this](uint32_t const index) { FindNormals(*m_nodes[index]); });

		std::vector<uint32_t> const straightened{ FindStraightened(others, isOther) };
		ownAll(straightened);
		isWhole = isWhole && ForEach(straightened, [this](uint32_t const index) { StraightenEdges(*m_nodes[index]); });

		others.append_range(straightened);
		others.append_range(FindAllOver(straightened));
		KeepOnce(others);
		ownAll(others);

		std::vector<STileRows> otherRows(m_nodes.size());

		isWhole = isWhole && ForEachByLevel(others, [&](uint32_t const index)
		{
			FindHeights(*m_nodes[index]);
			FindError(*m_nodes[index]);
			UpdateGaps(before, index, isOwn, otherRows);
		});

		if (isWhole)
		{
			uint64_t const edition{ ++gNumEditions };

			for (uint32_t index{ 0u }; index < m_nodes.size(); ++index)
			{
				if (isOwn[index] != 0u)
				{
					m_nodes[index]->edition = edition;
				}
			}

			FindBounds();
		}
		else
		{
			result = std::unexpected{ std::string{ CalledOff } };
		}
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
std::vector<uint32_t> CHeightField::FindAllOver(std::span<uint32_t const> const nodes) const
{
	std::vector<uint32_t> over;

	for (uint32_t const index : nodes)
	{
		for (uint32_t parent{ m_nodes[index]->parent }; parent != InvalidIndex; parent = m_nodes[parent]->parent)
		{
			over.emplace_back(parent);
		}
	}

	KeepOnce(over);

	return over;
}

//////////////////////////////////////////////////////////////////////////
std::vector<uint32_t> CHeightField::FindLeaning(CHeightField const& before, std::span<uint32_t const> const others, std::span<uint8_t const> const isOther) const
{
	std::vector<uint32_t> leaning;

	for (uint32_t const index : others)
	{
		STile const& tile{ m_nodes[index]->tile };

		for (Math::IVec2 const& beyond : Beyond)
		{
			uint32_t const beside{ FindNode(tile.level, tile.place + beyond) };

			if (beside != InvalidIndex && isOther[beside] == 0u)
			{
				leaning.emplace_back(beside);
			}
		}
	}

	KeepOnce(leaning);
	std::erase_if(leaning, [&](uint32_t const index) { return !HasOtherSlopeBeside(before, index, isOther); });
	leaning.append_range(others);

	return leaning;
}

//////////////////////////////////////////////////////////////////////////
std::vector<uint32_t> CHeightField::FindStraightened(std::span<uint32_t const> const others, std::span<uint8_t const> const isOther) const
{
	std::vector<uint32_t> straightened;

	for (uint32_t const index : others)
	{
		STile const& tile{ m_nodes[index]->tile };

		if (m_nodes[index]->coarserSides != 0u)
		{
			straightened.emplace_back(index);
		}

		for (Math::IVec2 const& beyond : Beyond)
		{
			// Of the finer ones there those whose edge runs between this one's samples.
			uint32_t const beside{ FindNode(tile.level, tile.place + beyond) };

			for (uint32_t child{ 0u }; child < 4u && beside != InvalidIndex; ++child)
			{
				uint32_t const finer{ m_nodes[beside]->children[child] };

				if (finer != InvalidIndex && IsStraightenedBy(*m_nodes[finer], isOther))
				{
					straightened.emplace_back(finer);
				}
			}
		}
	}

	KeepOnce(straightened);

	return straightened;
}

//////////////////////////////////////////////////////////////////////////
bool CHeightField::IsStraightenedBy(SNode const& node, std::span<uint8_t const> const isOther) const
{
	bool isStraightened{ false };

	for (uint32_t side{ 0u }; side < NumSides && !isStraightened; ++side)
	{
		isStraightened = (node.coarserSides & (1u << side)) != 0u && isOther[FindNode(node.tile.level + 1u, GetParentPlace(node.tile.place + Beyond[side]))] != 0u;
	}

	return isStraightened;
}

// Of a node that is as it was: whether one beside it has other samples next to the edge they share, by which its normals there go.
//////////////////////////////////////////////////////////////////////////
bool CHeightField::HasOtherSlopeBeside(CHeightField const& before, uint32_t const node, std::span<uint8_t const> const isOther) const
{
	bool hasOther{ false };

	for (uint32_t side{ 0u }; side < NumSides && !hasOther; ++side)
	{
		uint32_t const beside{ FindNode(m_nodes[node]->tile.level, m_nodes[node]->tile.place + Beyond[side]) };

		for (uint32_t along{ 0u }; along < SamplesPerSide && !hasOther && beside != InvalidIndex && isOther[beside] != 0u; ++along)
		{
			// Its own row next to the edge.
			bool const        isAlongZ{ side == std::to_underlying(ESide::LeastX) || side == std::to_underlying(ESide::MostX) };
			uint32_t const    nextToEdge{ (side == std::to_underlying(ESide::LeastX) || side == std::to_underlying(ESide::LeastZ)) ? QuadsPerTile - 1u : 1u };
			Math::UVec2 const sample{ isAlongZ ? nextToEdge : along, isAlongZ ? along : nextToEdge };
			SNode const&      one{ *before.m_nodes[beside] };
			SNode const&      other{ *m_nodes[beside] };

			hasOther = HasGroundAt(one.tile, sample.x, sample.y) != HasGroundAt(other.tile, sample.x, sample.y) || GetGiven(one, sample) != GetGiven(other, sample);
		}
	}

	return hasOther;
}

//////////////////////////////////////////////////////////////////////////
uint32_t CHeightField::FindNode(uint32_t const level, Math::IVec2 const& place) const
{
	TGE_ASSERT(level < m_numLevels, "a terrain is asked for a node of a level it has not");

	return FindNodeIn(*m_pLayout, level, place);
}

//////////////////////////////////////////////////////////////////////////
bool CHeightField::HasFamily(uint32_t const node) const
{
	return std::ranges::any_of(m_nodes[node]->children, [this](uint32_t const child) { return child != InvalidIndex && HasSamples(*m_nodes[child]); });
}

//////////////////////////////////////////////////////////////////////////
std::shared_ptr<CHeightField const> CHeightField::WithNodes(std::span<SNodeAt const> const nodes) const
{
	auto field{ std::make_shared<CHeightField>() };
	CopyTo(*field);

	for (SNodeAt const& at : nodes)
	{
		TGE_ASSERT(at.pNode->tile.place == m_pLayout->places[at.index], "a node of another place, or of another ground");
		field->m_nodes.Replace(at.index, at.pNode);
	}

	field->FindBounds();

	return field;
}

//////////////////////////////////////////////////////////////////////////
SNodeSamples CHeightField::GetSamples(uint32_t const node) const
{
	SNode const& from{ *m_nodes[node] };
	TGE_ASSERT(HasSamples(from), "a node whose samples are not there");

	SNodeSamples samples{ .heights    = from.tile.heights,
		                  .holes      = from.tile.holes,
		                  .kinds      = from.tile.kinds,
		                  .painted    = from.tile.painted,
		                  .givenEdges = from.givenEdges,
		                  .ring       = {},
		                  .pGaps      = from.pGaps };
	std::ranges::transform(from.patches, samples.kindsUnder.begin(), &SPatch::kinds);
	FindRing(from, samples.ring);

	return samples;
}

//////////////////////////////////////////////////////////////////////////
std::expected<std::shared_ptr<SNode>, std::string> CHeightField::MakeNode(uint32_t const node, SNodeSamples&& samples) const
{
	std::expected<std::shared_ptr<SNode>, std::string> made;

	SNode const&     known{ *m_nodes[node] };
	constexpr size_t NumQuads{ size_t{ QuadsPerTile } * QuadsPerTile };

	auto pNode{ std::make_shared<SNode>() };
	pNode->tile = STile{ .place = known.tile.place, .level = known.tile.level, .heights = std::move(samples.heights), .holes = std::move(samples.holes), .kinds = std::move(samples.kinds), .painted = std::move(samples.painted) };

	bool const hasEdges{ samples.givenEdges.size() == ((known.coarserSides != 0u) ? size_t{ NumSides } * SamplesPerSide : 0u) };
	bool const hasGaps{ known.isLeaf ? samples.pGaps == nullptr
		                             : samples.pGaps != nullptr && samples.pGaps->over.size() == NumQuads && samples.pGaps->under.size() == NumQuads
		                                   && samples.pGaps->highest.size() == samples.pGaps->lowest.size() && (samples.pGaps->highest.empty() || samples.pGaps->highest.size() == NumQuads) };

	if (IsWhole(pNode->tile) && hasEdges && hasGaps)
	{
		pNode->edition      = known.edition;
		pNode->children     = known.children;
		pNode->parent       = known.parent;
		pNode->lowest       = known.lowest;
		pNode->highest      = known.highest;
		pNode->error        = known.error;
		pNode->coarserSides = known.coarserSides;
		pNode->isLeaf       = known.isLeaf;
		pNode->givenEdges   = std::move(samples.givenEdges);
		pNode->pGaps        = std::move(samples.pGaps);

		for (uint32_t patch{ 0u }; patch < PatchesPerTile; ++patch)
		{
			pNode->patches[patch]       = FindPatch(pNode->tile, patch % PatchesPerSide, patch / PatchesPerSide);
			pNode->patches[patch].kinds = samples.kindsUnder[patch];
		}

		MakeNormals(*pNode, samples.ring, GetSlopeOfStep(known.tile.level));
		made = std::move(pNode);
	}
	else
	{
		made = std::unexpected{ std::format("the samples of the node at {}, {} of level {} are not those of one", known.tile.place.x, known.tile.place.y, known.tile.level) };
	}

	return made;
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::CopyTo(CHeightField& field) const
{
	field.m_nodes        = m_nodes;
	field.m_pLayout      = m_pLayout;
	field.m_numLevels    = m_numLevels;
	field.m_spacing      = m_spacing;
	field.m_heightOffset = m_heightOffset;
	field.m_heightStep   = m_heightStep;
}

//////////////////////////////////////////////////////////////////////////
float CHeightField::GetSlopeOfStep(uint32_t const level) const
{
	return m_heightStep / (m_spacing * static_cast<float>(1u << level));
}

//////////////////////////////////////////////////////////////////////////
uint32_t CHeightField::GetFirstRoot() const
{
	return m_pLayout->levelStarts[m_numLevels - 1u];
}

//////////////////////////////////////////////////////////////////////////
uint32_t CHeightField::GetCoarserBeside(uint32_t const node, ESide const side) const
{
	return m_pLayout->coarserBesides[node][std::to_underlying(side)];
}

//////////////////////////////////////////////////////////////////////////
bool CHeightField::HasSameTiles(CHeightField const& other) const
{
	auto const isCutAlike = [](SLayout const* const pOne, SLayout const* const pOther)
	{
		return pOne == pOther || (pOne != nullptr && pOther != nullptr && pOne->levelStarts == pOther->levelStarts && pOne->places == pOther->places && pOne->isLeaf == pOther->isLeaf);
	};

	return m_spacing == other.m_spacing && m_heightOffset == other.m_heightOffset && m_heightStep == other.m_heightStep && isCutAlike(m_pLayout.get(), other.m_pLayout.get());
}

//////////////////////////////////////////////////////////////////////////
std::vector<uint32_t> CHeightField::FindUnshared(CHeightField const& other) const
{
	TGE_ASSERT(m_nodes.size() == other.m_nodes.size(), "two terrains of other tiles have no nodes at the same places");

	std::vector<uint32_t> unshared;

	for (uint32_t index{ 0u }; index < m_nodes.size(); ++index)
	{
		if (index % CNodeList::NodesPerChunk == 0u && m_nodes.SharesChunk(other.m_nodes, index / CNodeList::NodesPerChunk))
		{
			index += CNodeList::NodesPerChunk - 1u;
		}
		else if (!SharesNode(other, index))
		{
			unshared.emplace_back(index);
		}
	}

	return unshared;
}

//////////////////////////////////////////////////////////////////////////
std::optional<SGroundHeight> CHeightField::FindHeight(Math::Vec2 const& place) const
{
	std::optional<SGroundHeight> height;

	Math::DVec2 const steps{ Math::DVec2{ place } / static_cast<double>(m_spacing) };

	for (uint32_t level{ m_numLevels }; level-- > 0u && !height.has_value();)
	{
		double const      tileSize{ static_cast<double>(QuadsPerTile << level) };
		Math::DVec2 const tile{ Math::Floor(steps.x / tileSize), Math::Floor(steps.y / tileSize) };

		if (glm::all(glm::lessThanEqual(glm::abs(tile), Math::DVec2{ static_cast<double>(MaxSteps) })))
		{
			uint32_t const index{ FindNode(level, Math::IVec2{ tile }) };

			if (index == InvalidIndex)
			{
				break;
			}

			SNode const& node{ *m_nodes[index] };

			if (!HasFamily(index))
			{
				TGE_ASSERT(HasSamples(node), "a ground is asked for its height before its coarsest level is there");

				Math::DVec2 const quads{ (steps - tile * tileSize) / static_cast<double>(1u << level) };
				Math::UVec2 const quad{ glm::min(Math::UVec2{ quads }, Math::UVec2{ QuadsPerTile - 1u }) };
				Math::DVec2 const within{ quads - Math::DVec2{ quad } };

				if (IsHole(node.tile, quad.x, quad.y))
				{
					break;
				}

				double const sample{ GetSampleOn(GetSlope(GetQuad(node.tile, quad.x, quad.y), within.x + within.y > 1.0), within) };
				height = SGroundHeight{ .height = static_cast<float>(static_cast<double>(m_heightOffset) + static_cast<double>(m_heightStep) * sample), .error = node.error };
			}
		}
	}

	return height;
}

//////////////////////////////////////////////////////////////////////////
std::optional<SRayHit> CHeightField::Raycast(Math::SRay const& ray, float const reach) const
{
	double const spacing{ static_cast<double>(m_spacing) };
	double const heightStep{ static_cast<double>(m_heightStep) };

	SRayWalk walk;
	walk.origin    = Math::DVec3{ static_cast<double>(ray.origin.x) / spacing, (static_cast<double>(ray.origin.y) - static_cast<double>(m_heightOffset)) / heightStep,
		                          static_cast<double>(ray.origin.z) / spacing };
	walk.direction = Math::DVec3{ static_cast<double>(ray.direction.x) / spacing, static_cast<double>(ray.direction.y) / heightStep, static_cast<double>(ray.direction.z) / spacing };

	auto const isFinite = [](Math::DVec3 const& way) { return Math::IsFinite(way.x) && Math::IsFinite(way.y) && Math::IsFinite(way.z); };

	if (m_nodes.size() > 0u && isFinite(walk.origin) && isFinite(walk.direction) && walk.direction != Math::DVec3{ 0.0 })
	{
		// From where it comes near the ground's heights: a ray straight down has no other end but its reach.
		walk.span = Clip(SSpan{ .enter = 0.0, .leave = static_cast<double>(reach) }, walk.origin.y, walk.direction.y, -1.0,
		                 static_cast<double>(std::numeric_limits<uint16_t>::max()) + 1.0);

		std::array<uint32_t, MaxCoarsestNodes> coarsest{};
		uint32_t const                         start{ GetFirstRoot() };

		coarsest.fill(InvalidIndex);
		std::ranges::iota(std::span{ coarsest }.first(m_nodes.size() - start), start);
		WalkInOrder(coarsest, walk);
	}

	return walk.hit;
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::WalkInOrder(std::span<uint32_t const, 4u> const nodes, SRayWalk& walk) const
{
	std::array<SOnTheWay, 4> inOrder{};
	uint32_t                 numReached{ 0u };

	for (uint32_t const node : nodes)
	{
		SSpan const span{ (node != InvalidIndex) ? GetSpanOver(walk, m_nodes[node]->tile) : SSpan{ .enter = 0.0, .leave = -1.0 } };

		if (span.enter <= span.leave)
		{
			// Put in its place as it comes: of so few std::ranges::sort has GCC 16 warn of its own loop for many, at -O3.
			SOnTheWay const next{ .enter = span.enter, .leave = span.leave, .node = node };
			uint32_t        at{ numReached++ };

			for (; at > 0u && next < inOrder[at - 1u]; --at)
			{
				inOrder[at] = inOrder[at - 1u];
			}

			inOrder[at] = next;
		}
	}

	for (SOnTheWay const& next : std::span{ inOrder }.first(numReached))
	{
		// Along a border two are over the same stretch, and the second may have the nearer ground.
		if (!walk.hit.has_value() || next.enter < static_cast<double>(walk.hit->distance))
		{
			Walk(next, walk);
		}
	}
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::Walk(SOnTheWay const& next, SRayWalk& walk) const
{
	SNode const& node{ *m_nodes[next.node] };
	double const enter{ GetHeightAt(walk, next.enter) };
	double const leave{ GetHeightAt(walk, next.leave) };

	// By more than a step: at a seam that is the tile's highest line the one before may have found the ray over it by a rounding.
	bool const passes{ Math::Min(enter, leave) > static_cast<double>(node.highest) + 1.0 || Math::Max(enter, leave) < static_cast<double>(node.lowest) - 1.0 };

	if (passes)
	{
		walk.isSideKnown = false;
	}
	else if (!HasFamily(next.node))
	{
		WalkQuads(node, walk);
	}
	else
	{
		WalkInOrder(node.children, walk);
	}
}

//////////////////////////////////////////////////////////////////////////
void CHeightField::WalkQuads(SNode const& node, SRayWalk& walk) const
{
	constexpr int32_t LastQuad{ static_cast<int32_t>(QuadsPerTile) - 1 };

	SSpan const       span{ GetSpanOver(walk, node.tile) };
	double const      quadSize{ static_cast<double>(1u << node.tile.level) };
	Math::DVec2 const corner{ Math::DVec2{ node.tile.place } * static_cast<double>(QuadsPerTile) };
	Math::DVec2 const step{ walk.direction.x / quadSize, walk.direction.z / quadSize };

	auto const placeAt = [&](double const distance) { return GetPlaceAt(walk, distance) / quadSize - corner; };
	auto const heightOver = [&](SSlope const& slope, Math::IVec2 const& quad, double const distance)
	{
		return GetHeightAt(walk, distance) - GetSampleOn(slope, placeAt(distance) - Math::DVec2{ quad });
	};

	// Where it crosses into the next quad along an axis.
	auto const crossing = [&](Math::IVec2 const& quad, int32_t const axis)
	{
		double const edge{ static_cast<double>(quad[axis] + ((step[axis] > 0.0) ? 1 : 0)) };

		return (step[axis] != 0.0) ? Math::Max(span.enter + (edge - placeAt(span.enter)[axis]) / step[axis], span.enter) : std::numeric_limits<double>::infinity();
	};

	Math::IVec2 quad{ glm::clamp(Math::IVec2{ glm::floor(placeAt(span.enter)) }, Math::IVec2{ 0 }, Math::IVec2{ LastQuad }) };
	double      from{ span.enter };
	bool        hasHit{ false };

	walk.isSideKnown = walk.isSideKnown && walk.left == span.enter;

	for (bool isInside{ true }; isInside && !hasHit;)
	{
		Math::DVec2 const crossings{ crossing(quad, 0), crossing(quad, 1) };
		double const      to{ Math::Max(Math::Min(Math::Min(crossings.x, crossings.y), span.leave), from) };

		if (IsHole(node.tile, static_cast<uint32_t>(quad.x), static_cast<uint32_t>(quad.y)))
		{
			walk.isSideKnown = false;
		}
		else
		{
			// Its two triangles part where x and z within it add up to 1.
			SQuad const       corners{ GetQuad(node.tile, static_cast<uint32_t>(quad.x), static_cast<uint32_t>(quad.y)) };
			Math::DVec2 const entry{ placeAt(from) - Math::DVec2{ quad } };
			double const      sumStep{ step.x + step.y };
			double const      parting{ (sumStep != 0.0) ? Math::Clamp(from + (1.0 - entry.x - entry.y) / sumStep, from, to) : to };

			for (SSpan const& part : { SSpan{ from, parting }, SSpan{ parting, to } })
			{
				Math::DVec2 const middle{ placeAt(0.5 * (part.enter + part.leave)) - Math::DVec2{ quad } };
				SSlope const      slope{ GetSlope(corners, middle.x + middle.y > 1.0) };
				double const      enter{ heightOver(slope, quad, part.enter) };
				double const      leave{ heightOver(slope, quad, part.leave) };

				if (!walk.isSideKnown)
				{
					walk.isSideKnown = true;
					walk.isAbove     = enter >= 0.0;
				}

				// By the side it was on, not by the sign here: at a seam two triangles round the same height each its own way.
				bool const hasCrossed{ (enter >= 0.0) != walk.isAbove };

				if (!hasHit && (hasCrossed || (leave >= 0.0) != walk.isAbove))
				{
					double const distance{ hasCrossed ? part.enter : part.enter + (part.leave - part.enter) * enter / (enter - leave) };
					double const rise{ static_cast<double>(m_heightStep) / (static_cast<double>(m_spacing) * quadSize) };

					hasHit = true;

					if (!walk.hit.has_value() || distance < static_cast<double>(walk.hit->distance))
					{
						walk.hit = SRayHit{ .distance = static_cast<float>(distance),
							                .normal   = Math::Vec3{ glm::normalize(Math::DVec3{ -slope.alongX * rise, 1.0, -slope.alongZ * rise }) },
							                .error    = node.error };
					}
				}
			}
		}

		isInside = to < span.leave;

		if (isInside)
		{
			int32_t const axis{ (crossings.x <= crossings.y) ? 0 : 1 };

			quad[axis] += (step[axis] > 0.0) ? 1 : -1;
			isInside = quad[axis] >= 0 && quad[axis] <= LastQuad;
		}

		from = to;
	}

	walk.left = span.leave;
}
} // namespace Tge::Terrain
