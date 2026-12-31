#include "find_level_gaps.hpp"

#include <tge/math/functions.hpp>
#include <tge/math/types.hpp>
#include <tge/terrain/grid.hpp>
#include <tge/terrain/level_gaps.hpp>
#include <tge/terrain/tile.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <span>
#include <vector>

namespace Tge::Terrain
{
namespace
{
constexpr uint32_t HalfTile{ QuadsPerTile / 2u };
constexpr size_t   QuadsInAll{ size_t{ QuadsPerTile } * QuadsPerTile };

// Signed, whose larger and smaller the compiler finds several of at once.
using TQuadRow   = std::array<int32_t, QuadsPerTile>;
using TSampleRow = std::array<int32_t, SamplesPerSide>;

enum class EGap : uint8_t
{
	Over,
	Under
};

// No sample is less far than this.
template <EGap gap>
constexpr uint16_t Nearest{ (gap == EGap::Over) ? uint16_t{ 0u } : std::numeric_limits<uint16_t>::max() };

//////////////////////////////////////////////////////////////////////////
template <EGap gap>
int32_t GetFurther(int32_t const one, int32_t const other)
{
	return (gap == EGap::Over) ? Math::Max(one, other) : Math::Min(one, other);
}

//////////////////////////////////////////////////////////////////////////
// Of a row of quads, from a sample on, the furthest corner of each.
template <EGap gap>
void FindFurthestCorners(uint16_t const* const pSamples, std::span<int32_t> const outCorners)
{
	uint16_t const* const pNext{ pSamples + SamplesPerSide };

	for (uint32_t x{ 0u }; x < outCorners.size(); ++x)
	{
		outCorners[x] = GetFurther<gap>(GetFurther<gap>(pSamples[x], pSamples[x + 1u]), GetFurther<gap>(pNext[x], pNext[x + 1u]));
	}
}

//////////////////////////////////////////////////////////////////////////
// Of a row of the finer tile's samples by how much they lie over the node's ground, or under it, twice.
template <EGap gap>
void FindSampleGaps(STile const& tile, Math::UVec2 const& first, STile const& finer, uint32_t const z, TSampleRow& outGaps)
{
	constexpr int32_t Sign{ (gap == EGap::Over) ? 1 : -1 };

	uint16_t const* const pLeast{ tile.heights.data() + size_t{ first.y + z / 2u } * SamplesPerSide + first.x };
	uint16_t const* const pMost{ pLeast + size_t{ z % 2u } * SamplesPerSide };
	uint16_t const* const pFiner{ finer.heights.data() + size_t{ z } * SamplesPerSide };

	// The node's ground at the finer samples, twice.
	TSampleRow surface{};

	for (uint32_t half{ 0u }; half < HalfTile; ++half)
	{
		surface[2u * half]      = pLeast[half] + pMost[half];
		surface[2u * half + 1u] = pLeast[half + 1u] + pMost[half];
	}

	surface[QuadsPerTile] = pLeast[HalfTile] + pMost[HalfTile];

	for (uint32_t x{ 0u }; x < SamplesPerSide; ++x)
	{
		outGaps[x] = Sign * (2 * pFiner[x] - surface[x]);
	}
}

//////////////////////////////////////////////////////////////////////////
// The finer ground lies off the child's by what is known of that, and the child's off the node's, which are furthest apart at a sample of the child: its
// triangles cut the node's along their edges.
template <EGap gap>
void AddGaps(STile const& tile, Math::UVec2 const& first, STile const& finer, std::span<uint16_t const> const finerGaps, std::span<uint16_t const> const finerFurthest,
             STileRows const& rows, std::span<uint16_t> const outGaps, std::span<uint16_t> const outFurthest)
{
	constexpr int32_t Sign{ (gap == EGap::Over) ? 1 : -1 };
	constexpr EGap    Other{ (gap == EGap::Over) ? EGap::Under : EGap::Over };

	bool const isFinest{ finerGaps.empty() };

	std::array<TSampleRow, 2>     sampleGaps{};  // of the rows at the quads' least and most z, by turns
	std::array<int32_t, HalfTile> corners{};
	TQuadRow                      cornerUnder{};
	TQuadRow                      furthest{};
	TQuadRow                      halfSteps{};

	FindSampleGaps<gap>(tile, first, finer, rows.first, sampleGaps[rows.first % 2u]);

	for (uint32_t z{ rows.first }; z < rows.end; ++z)
	{
		size_t const ownRow{ size_t{ first.y + z / 2u } * QuadsPerTile + first.x };
		size_t const finersRow{ size_t{ z } * QuadsPerTile };

		FindSampleGaps<gap>(tile, first, finer, z + 1u, sampleGaps[(z + 1u) % 2u]);
		FindFurthestCorners<Other>(tile.heights.data() + size_t{ first.y + z / 2u } * SamplesPerSide + first.x, corners);

		for (uint32_t half{ 0u }; half < HalfTile; ++half)
		{
			cornerUnder[2u * half]      = corners[half];
			cornerUnder[2u * half + 1u] = corners[half];
		}

		if (isFinest)
		{
			FindFurthestCorners<gap>(finer.heights.data() + size_t{ z } * SamplesPerSide, furthest);
			halfSteps.fill(0);
		}
		else
		{
			std::ranges::copy(finerFurthest.subspan(finersRow, QuadsPerTile), furthest.begin());
			std::ranges::transform(finerGaps.subspan(finersRow, QuadsPerTile), halfSteps.begin(), GetHalfSteps);
		}

		int32_t const* const pLeast{ sampleGaps[0].data() };
		int32_t const* const pMost{ sampleGaps[1].data() };

		// As far as the finer ground may lie off the node's whatever is known of the levels between.
		auto const findWhole = [&furthest, &cornerUnder](uint32_t const x) { return Math::Max(2 * Sign * (furthest[x] - cornerUnder[x]), 0); };

		auto const findGap = [&](uint32_t const x)
		{
			int32_t const widest{ Math::Max(Math::Max(pLeast[x], pLeast[x + 1u]), Math::Max(pMost[x], pMost[x + 1u])) };

			return Math::Min(Math::Max(widest, 0) + halfSteps[x], findWhole(x));
		};

		if (finer.holes.empty())
		{
			for (uint32_t x{ 0u }; x < QuadsPerTile; ++x)
			{
				halfSteps[x] = findGap(x);
			}
		}
		else
		{
			for (uint32_t x{ 0u }; x < QuadsPerTile; ++x)
			{
				bool const isHole{ ((finer.holes[z * HoleWordsPerRow + x / 32u] >> (x % 32u)) & 1u) != 0u };

				// Where the finer node has a hole one finer still may have ground: up to half of the hole.
				halfSteps[x] = isHole ? (isFinest ? 0 : findWhole(x)) : findGap(x);
				furthest[x]  = (isHole && isFinest) ? int32_t{ Nearest<gap> } : furthest[x];
			}
		}

		for (uint32_t x{ 0u }; x < HalfTile; ++x)
		{
			int32_t const widest{ Math::Max(int32_t{ outGaps[ownRow + x] }, Math::Max(halfSteps[2u * x], halfSteps[2u * x + 1u])) };

			outGaps[ownRow + x]     = static_cast<uint16_t>(Math::Min(widest, int32_t{ MostGap }));
			outFurthest[ownRow + x] = static_cast<uint16_t>(GetFurther<gap>(outFurthest[ownRow + x], GetFurther<gap>(furthest[2u * x], furthest[2u * x + 1u])));
		}
	}
}
} // namespace

//////////////////////////////////////////////////////////////////////////
void SpreadGaps(std::span<uint16_t const> const gaps, uint32_t const z, std::span<int32_t, SamplesPerSide> const outSamples)
{
	constexpr uint32_t LastQuad{ QuadsPerTile - 1u };

	uint16_t const* const pBefore{ gaps.data() + size_t{ (z > 0u) ? z - 1u : 0u } * QuadsPerTile };
	uint16_t const* const pAfter{ gaps.data() + size_t{ Math::Min(z, LastQuad) } * QuadsPerTile };
	TQuadRow              widest{};

	for (uint32_t x{ 0u }; x < QuadsPerTile; ++x)
	{
		widest[x] = GetHalfSteps(Math::Max(pBefore[x], pAfter[x]));
	}

	outSamples[0]            = widest[0];
	outSamples[QuadsPerTile] = widest[LastQuad];

	for (uint32_t x{ 1u }; x < QuadsPerTile; ++x)
	{
		outSamples[x] = Math::Max(widest[x - 1u], widest[x]);
	}
}

//////////////////////////////////////////////////////////////////////////
SLevelGaps MakeEmptyGaps()
{
	return SLevelGaps{ .over    = std::vector<uint16_t>(QuadsInAll, uint16_t{ 0u }),
		               .under   = std::vector<uint16_t>(QuadsInAll, uint16_t{ 0u }),
		               .highest = std::vector<uint16_t>(QuadsInAll, Nearest<EGap::Over>),
		               .lowest  = std::vector<uint16_t>(QuadsInAll, Nearest<EGap::Under>) };
}

//////////////////////////////////////////////////////////////////////////
STileRows FindLevelGaps(STile const& tile, uint32_t const child, STile const& finer, SLevelGaps const* const pFiner, STileRows const& finerRows, SLevelGaps& outGaps)
{
	Math::UVec2 const first{ HalfTile * Math::UVec2{ child & 1u, child >> 1u } };
	STileRows const   ownRows{ .first = first.y + finerRows.first / 2u, .end = first.y + (finerRows.end + 1u) / 2u };

	if (finerRows.HasAny())
	{
		STileRows const wholeRows{ .first = 2u * (finerRows.first / 2u), .end = 2u * ((finerRows.end + 1u) / 2u) };

		for (uint32_t z{ ownRows.first }; z < ownRows.end; ++z)
		{
			size_t const row{ size_t{ z } * QuadsPerTile + first.x };

			std::ranges::fill(std::span{ outGaps.over }.subspan(row, HalfTile), uint16_t{ 0u });
			std::ranges::fill(std::span{ outGaps.under }.subspan(row, HalfTile), uint16_t{ 0u });
			std::ranges::fill(std::span{ outGaps.highest }.subspan(row, HalfTile), Nearest<EGap::Over>);
			std::ranges::fill(std::span{ outGaps.lowest }.subspan(row, HalfTile), Nearest<EGap::Under>);
		}

		SLevelGaps const none;
		SLevelGaps const& of{ (pFiner != nullptr) ? *pFiner : none };

		AddGaps<EGap::Over>(tile, first, finer, of.over, of.highest, wholeRows, outGaps.over, outGaps.highest);
		AddGaps<EGap::Under>(tile, first, finer, of.under, of.lowest, wholeRows, outGaps.under, outGaps.lowest);
	}

	return finerRows.HasAny() ? ownRows : STileRows{};
}
} // namespace Tge::Terrain
