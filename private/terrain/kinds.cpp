#include <tge/terrain/kinds.hpp>

#include <tge/math/types.hpp>
#include <tge/terrain/grid.hpp>
#include <tge/terrain/holes.hpp>
#include <tge/terrain/painted.hpp>
#include <tge/terrain/tile.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <numeric>
#include <set>
#include <span>
#include <unordered_map>
#include <utility>

namespace Tge::Terrain
{
namespace
{
// A sample of a tile, by their places in their lists.
using TSample = std::pair<uint32_t, uint32_t>;
using TShared = std::unordered_map<uint64_t, std::vector<TSample>>;
using TQuad   = std::pair<uint32_t, uint32_t>;  // likewise

constexpr uint32_t MostGivingWay{ 4u };

//////////////////////////////////////////////////////////////////////////
bool IsAtEdge(uint32_t const sample)
{
	uint32_t const x{ sample % SamplesPerSide };
	uint32_t const z{ sample / SamplesPerSide };

	return x == 0u || z == 0u || x == QuadsPerTile || z == QuadsPerTile;
}

//////////////////////////////////////////////////////////////////////////
// By the steps from the terrain's origin.
uint64_t GetKey(STile const& tile, uint32_t const sample)
{
	Math::IVec2 const within{ static_cast<int32_t>(sample % SamplesPerSide), static_cast<int32_t>(sample / SamplesPerSide) };
	Math::IVec2 const steps{ (tile.place * static_cast<int32_t>(QuadsPerTile) + within) * static_cast<int32_t>(1u << tile.level) };

	return (static_cast<uint64_t>(static_cast<uint32_t>(steps.y)) << 32u) | static_cast<uint32_t>(steps.x);
}

//////////////////////////////////////////////////////////////////////////
TShared FindShared(std::vector<STile> const& tiles)
{
	TShared shared;

	for (uint32_t tile{ 0u }; tile < tiles.size(); ++tile)
	{
		for (uint32_t sample{ 0u }; sample < SamplesPerTile; ++sample)
		{
			if (IsAtEdge(sample))
			{
				shared[GetKey(tiles[tile], sample)].emplace_back(tile, sample);
			}
		}
	}

	return shared;
}

//////////////////////////////////////////////////////////////////////////
// By kind its place in the order of how much ground it is, the most first.
std::array<uint32_t, MaxKinds> FindRanks(std::vector<STile> const& tiles)
{
	std::array<uint64_t, MaxKinds> amounts{};
	std::array<uint32_t, MaxKinds> order{};
	std::array<uint32_t, MaxKinds> ranks{};

	for (STile const& tile : tiles)
	{
		for (uint32_t sample{ 0u }; sample < SamplesPerTile; ++sample)
		{
			if (HasGroundAt(tile, sample % SamplesPerSide, sample / SamplesPerSide))
			{
				SKinds const kinds{ tile.kinds.empty() ? SKinds{} : UnpackKinds(tile.kinds[sample]) };

				amounts[kinds.first]  += uint64_t{ WholeShare - kinds.share } << (2u * tile.level);
				amounts[kinds.second] += uint64_t{ kinds.share } << (2u * tile.level);
			}
		}
	}

	std::iota(order.begin(), order.end(), 0u);
	std::ranges::stable_sort(order, [&amounts](uint32_t const one, uint32_t const other) { return amounts[one] > amounts[other]; });

	for (uint32_t rank{ 0u }; rank < MaxKinds; ++rank)
	{
		ranks[order[rank]] = rank;
	}

	return ranks;
}

// The tiles while their quads are gone over, in the order of the tiles and of the quads in them.
struct SLimiting final
{
	std::vector<STile>&                    tiles;
	TShared                                shared;
	std::array<uint32_t, MaxKinds>         ranks{};
	std::set<TQuad>                        toDo{};       // in this pass, once each quad was looked at
	std::set<TQuad>                        toDoNext{};   // before the one that is looked at: in the next pass
	TQuad                                  at{ 0u, 0u };
	std::unordered_map<uint64_t, uint32_t> numGivenWay{};  // by their keys, how often samples have changed for paint beside them
};

//////////////////////////////////////////////////////////////////////////
std::array<uint32_t, 4> GetCorners(uint32_t const quad)
{
	uint32_t const first{ quad / QuadsPerTile * SamplesPerSide + quad % QuadsPerTile };

	return { first, first + 1u, first + SamplesPerSide, first + SamplesPerSide + 1u };
}

//////////////////////////////////////////////////////////////////////////
// A bit a kind.
uint32_t GetKindsAt(STile const& tile, uint32_t const sample)
{
	SKinds const kinds{ UnpackKinds(tile.kinds.empty() ? uint16_t{ 0u } : tile.kinds[sample]) };

	return ((kinds.share < WholeShare) ? (1u << kinds.first) : 0u) | ((kinds.share > 0u) ? (1u << kinds.second) : 0u);
}

//////////////////////////////////////////////////////////////////////////
// None of a hole.
uint32_t GetKindsOf(STile const& tile, uint32_t const quad)
{
	uint32_t kinds{ 0u };

	for (uint32_t const corner : GetCorners(quad))
	{
		kinds |= GetKindsAt(tile, corner);
	}

	return IsHole(tile, quad % QuadsPerTile, quad / QuadsPerTile) ? 0u : kinds;
}

//////////////////////////////////////////////////////////////////////////
// The sample in each of the tiles that have it.
void ForEachOf(SLimiting const& limiting, TSample const& sample, auto const& act)
{
	auto const& [tile, own]{ sample };

	if (IsAtEdge(own))
	{
		std::ranges::for_each(limiting.shared.at(GetKey(limiting.tiles[tile], own)), act);
	}
	else
	{
		act(sample);
	}
}

//////////////////////////////////////////////////////////////////////////
void ForEachQuadAt(SLimiting const& limiting, TSample const& sample, auto const& act)
{
	ForEachOf(limiting, sample, [&act](TSample const& same)
	{
		uint32_t const x{ same.second % SamplesPerSide };
		uint32_t const z{ same.second / SamplesPerSide };

		for (uint32_t corner{ 0u }; corner < 4u; ++corner)
		{
			uint32_t const left{ corner & 1u };
			uint32_t const back{ corner >> 1u };

			if (x >= left && z >= back && x - left < QuadsPerTile && z - back < QuadsPerTile)
			{
				act(TQuad{ same.first, (z - back) * QuadsPerTile + x - left });
			}
		}
	});
}

//////////////////////////////////////////////////////////////////////////
void Put(SLimiting& limiting, TSample const& sample, uint16_t const kinds)
{
	ForEachOf(limiting, sample, [&limiting, kinds](TSample const& same)
	{
		limiting.tiles[same.first].kinds.resize(SamplesPerTile, 0u);
		limiting.tiles[same.first].kinds[same.second] = kinds;
	});
}

//////////////////////////////////////////////////////////////////////////
void Change(SLimiting& limiting, TSample const& sample, uint16_t const kinds)
{
	Put(limiting, sample, kinds);

	ForEachQuadAt(limiting, sample, [&limiting](TQuad const& quad) { ((quad > limiting.at) ? limiting.toDo : limiting.toDoNext).emplace(quad); });
}

//////////////////////////////////////////////////////////////////////////
// How many kinds too many the quads at these samples have between them.
uint32_t CountTooMany(SLimiting const& limiting, std::span<TSample const> const samples)
{
	std::array<TQuad, 32> seen{};
	uint32_t              numSeen{ 0u };
	uint32_t              numTooMany{ 0u };

	for (TSample const& sample : samples)
	{
		ForEachQuadAt(limiting, sample, [&](TQuad const& quad)
		{
			if (!std::ranges::contains(std::span{ seen }.first(numSeen), quad))
			{
				uint32_t const numKinds{ static_cast<uint32_t>(std::popcount(GetKindsOf(limiting.tiles[quad.first], quad.second))) };

				seen[numSeen] = quad;
				++numSeen;
				numTooMany += (numKinds > MaxKindsPerQuad) ? numKinds - MaxKindsPerQuad : 0u;
			}
		});
	}

	return numTooMany;
}

//////////////////////////////////////////////////////////////////////////
// Gives one or two of a quad's samples that are not painted a kind with which the quads there have fewer too many. The two of them it takes where one has to go
// out of the other's way. False where no kind does that.
bool MakeRoomForPaint(SLimiting& limiting, TQuad const& quad)
{
	std::array<TSample, 4>  free{};
	std::array<uint32_t, 4> choices{};  // a bit a kind: those there are around it
	uint32_t                numFree{ 0u };

	for (uint32_t const corner : GetCorners(quad.second))
	{
		auto const given{ limiting.numGivenWay.find(GetKey(limiting.tiles[quad.first], corner)) };

		if (!IsPainted(limiting.tiles[quad.first], corner) && (given == limiting.numGivenWay.end() || given->second < MostGivingWay))
		{
			free[numFree] = TSample{ quad.first, corner };
			ForEachQuadAt(limiting, free[numFree], [&](TQuad const& beside) { choices[numFree] |= GetKindsOf(limiting.tiles[beside.first], beside.second); });
			++numFree;
		}
	}

	uint32_t const numTooMany{ static_cast<uint32_t>(std::popcount(GetKindsOf(limiting.tiles[quad.first], quad.second))) };

	auto const getKinds = [&limiting](TSample const& sample) { return limiting.tiles[sample.first].kinds[sample.second]; };

	std::array<TSample, 2>  best{};
	std::array<uint32_t, 2> bestKinds{};
	uint32_t                numBest{ 0u };
	int32_t                 mostGained{ 0 };
	uint32_t                leastRank{ 0u };

	auto const tryKinds = [&](std::span<TSample const> const samples, std::span<uint32_t const> const kinds, uint32_t const numBefore)
	{
		std::array<uint16_t, 2> before{};
		uint32_t                rank{ 0u };  // the more of the ground is of it the better, and best what is there already

		for (uint32_t i{ 0u }; i < samples.size(); ++i)
		{
			bool const isThere{ (GetKindsAt(limiting.tiles[samples[i].first], samples[i].second) & (1u << kinds[i])) != 0u };
			before[i] = getKinds(samples[i]);
			rank     += isThere ? 0u : 1u + limiting.ranks[kinds[i]];
		}

		for (uint32_t i{ 0u }; i < samples.size(); ++i)
		{
			Put(limiting, samples[i], PackKinds(SKinds{ .first = kinds[i], .second = kinds[i] }));
		}

		uint32_t const numAfter{ CountTooMany(limiting, samples) };
		uint32_t const numHere{ static_cast<uint32_t>(std::popcount(GetKindsOf(limiting.tiles[quad.first], quad.second))) };

		for (uint32_t i{ 0u }; i < samples.size(); ++i)
		{
			Put(limiting, samples[i], before[i]);
		}

		// For all of the quads there, or for this one alone where others then have more too many: they may know a way.
		int32_t const gained{ static_cast<int32_t>(numBefore) - static_cast<int32_t>(numAfter) };
		bool const    helps{ gained > 0 || numHere < numTooMany };

		if (helps && (numBest == 0u || gained > mostGained || (gained == mostGained && rank < leastRank)))
		{
			mostGained = gained;
			leastRank  = rank;
			numBest    = static_cast<uint32_t>(samples.size());
			std::ranges::copy(samples, best.begin());
			std::ranges::copy(kinds, bestKinds.begin());
		}
	};

	auto const forEachKind = [](uint32_t const kinds, auto const& act)
	{
		for (uint32_t left{ kinds }; left != 0u; left &= left - 1u)
		{
			act(static_cast<uint32_t>(std::countr_zero(left)));
		}
	};

	for (uint32_t i{ 0u }; i < numFree; ++i)
	{
		std::array const one{ free[i] };
		uint32_t const   numBefore{ CountTooMany(limiting, one) };
		forEachKind(choices[i], [&](uint32_t const kind) { tryKinds(one, std::array{ kind }, numBefore); });
	}

	for (uint32_t i{ 0u }; i < numFree && mostGained <= 0; ++i)
	{
		for (uint32_t j{ i + 1u }; j < numFree; ++j)
		{
			std::array const two{ free[i], free[j] };
			uint32_t const   numBefore{ CountTooMany(limiting, two) };
			forEachKind(choices[i], [&](uint32_t const kind) { forEachKind(choices[j], [&](uint32_t const other) { tryKinds(two, std::array{ kind, other }, numBefore); }); });
		}
	}

	for (uint32_t i{ 0u }; i < numBest; ++i)
	{
		++limiting.numGivenWay[GetKey(limiting.tiles[best[i].first], best[i].second)];
		Change(limiting, best[i], PackKinds(SKinds{ .first = bestKinds[i], .second = bestKinds[i] }));
	}

	return numBest > 0u;
}

//////////////////////////////////////////////////////////////////////////
// The kind that a quad has least of goes, but for the one of them that most of the ground is: a kind that is `held` only where there is no other.
void DropLeast(SLimiting& limiting, TQuad const& quad, uint32_t const held)
{
	STile const&                   tile{ limiting.tiles[quad.first] };
	std::array<uint32_t, 4> const  corners{ GetCorners(quad.second) };
	std::array<uint32_t, MaxKinds> amounts{};
	uint32_t                       common{ MaxKinds };

	for (uint32_t const corner : corners)
	{
		SKinds const own{ UnpackKinds(tile.kinds[corner]) };
		amounts[own.first]  += WholeShare - own.share;
		amounts[own.second] += own.share;
	}

	for (uint32_t kind{ 0u }; kind < MaxKinds; ++kind)
	{
		common = (amounts[kind] > 0u && (common == MaxKinds || limiting.ranks[kind] < limiting.ranks[common])) ? kind : common;
	}

	uint32_t least{ common };

	// In the order the corners name them, by which the first of several equals goes.
	auto const look = [&](uint32_t const kind, uint32_t const mask)
	{
		bool const isAsked{ kind != common && amounts[kind] > 0u && (mask & (1u << kind)) != 0u };
		least = (isAsked && (least == common || amounts[kind] < amounts[least])) ? kind : least;
	};

	for (uint32_t const mask : { ~held, ~0u })
	{
		for (uint32_t i{ 0u }; i < 8u && (mask == ~held || least == common); ++i)
		{
			SKinds const own{ UnpackKinds(tile.kinds[corners[i / 2u]]) };
			look((i % 2u == 0u) ? own.first : own.second, mask);
		}
	}

	for (uint32_t const corner : corners)
	{
		SKinds const   own{ UnpackKinds(tile.kinds[corner]) };
		uint32_t const beside{ (own.first == least) ? own.second : own.first };

		if (own.first == least || own.second == least)
		{
			uint32_t const instead{ (beside == least) ? common : beside };
			Change(limiting, TSample{ quad.first, corner }, PackKinds(SKinds{ .first = instead, .second = instead }));
		}
	}
}

//////////////////////////////////////////////////////////////////////////
void Limit(SLimiting& limiting, TQuad const& quad)
{
	STile const& tile{ limiting.tiles[quad.first] };

	if (!tile.kinds.empty() && std::popcount(GetKindsOf(tile, quad.second)) > static_cast<int>(MaxKindsPerQuad))
	{
		uint32_t held{ 0u };

		for (uint32_t const corner : GetCorners(quad.second))
		{
			bool const isHeld{ IsPainted(tile, corner) || (!limiting.numGivenWay.empty() && limiting.numGivenWay.contains(GetKey(tile, corner))) };
			held |= isHeld ? GetKindsAt(tile, corner) : 0u;
		}

		limiting.at = quad;

		if (held == 0u || !MakeRoomForPaint(limiting, quad))
		{
			DropLeast(limiting, quad, held);
		}
	}
}
} // namespace

//////////////////////////////////////////////////////////////////////////
void LimitKinds(std::vector<STile>& tiles)
{
	SLimiting         limiting{ .tiles = tiles, .shared = FindShared(tiles), .ranks = FindRanks(tiles) };
	std::vector<bool> namesNone(tiles.size());
	std::ranges::transform(tiles, namesNone.begin(), [](STile const& tile) { return tile.kinds.empty(); });

	for (uint32_t tile{ 0u }; tile < tiles.size(); ++tile)
	{
		for (uint32_t quad{ 0u }; quad < QuadsPerTile * QuadsPerTile; ++quad)
		{
			Limit(limiting, TQuad{ tile, quad });
		}

		// This pass comes to all of them by itself.
		limiting.toDo.clear();
	}

	limiting.toDo.swap(limiting.toDoNext);

	// It ends: a sample gives way to paint so many times and no more, and every other change leaves one less with two kinds or one of a kind that there is more of.
	while (!limiting.toDo.empty())
	{
		while (!limiting.toDo.empty())
		{
			TQuad const quad{ limiting.toDo.extract(limiting.toDo.begin()).value() };
			Limit(limiting, quad);
		}

		limiting.toDo.swap(limiting.toDoNext);
	}

	// A kind that was only tried beside them left them naming kind 0 everywhere.
	for (uint32_t tile{ 0u }; tile < tiles.size(); ++tile)
	{
		if (namesNone[tile] && std::ranges::all_of(tiles[tile].kinds, [](uint16_t const kinds) { return kinds == 0u; }))
		{
			tiles[tile].kinds = {};
		}
	}
}
} // namespace Tge::Terrain
