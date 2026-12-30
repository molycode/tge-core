#include <tge/terrain/kinds.hpp>

#include <tge/math/types.hpp>
#include <tge/terrain/grid.hpp>
#include <tge/terrain/holes.hpp>
#include <tge/terrain/tile.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <numeric>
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

// What a quad is of: a kind and how much, over its corners.
struct SQuadKinds final
{
	std::array<uint32_t, 8> kinds{};
	std::array<uint32_t, 8> amounts{};
	uint32_t                numKinds{ 0u };
};

//////////////////////////////////////////////////////////////////////////
SQuadKinds GetQuadKinds(STile const& tile, std::array<uint32_t, 4> const& corners)
{
	SQuadKinds quad;

	auto const add = [&quad](uint32_t const kind, uint32_t const amount)
	{
		if (amount > 0u)
		{
			auto const     end{ quad.kinds.begin() + quad.numKinds };
			uint32_t const at{ static_cast<uint32_t>(std::find(quad.kinds.begin(), end, kind) - quad.kinds.begin()) };

			quad.kinds[at]    = kind;
			quad.amounts[at] += amount;
			quad.numKinds     = std::max(quad.numKinds, at + 1u);
		}
	};

	for (uint32_t const corner : corners)
	{
		SKinds const kinds{ UnpackKinds(tile.kinds[corner]) };

		add(kinds.first, WholeShare - kinds.share);
		add(kinds.second, kinds.share);
	}

	return quad;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
void LimitKinds(std::vector<STile>& tiles)
{
	TShared const                        shared{ FindShared(tiles) };
	std::array<uint32_t, MaxKinds> const ranks{ FindRanks(tiles) };

	auto const set = [&tiles, &shared](uint32_t const tile, uint32_t const sample, uint16_t const kinds)
	{
		if (IsAtEdge(sample))
		{
			for (auto const& [otherTile, otherSample] : shared.at(GetKey(tiles[tile], sample)))
			{
				tiles[otherTile].kinds.resize(SamplesPerTile, 0u);
				tiles[otherTile].kinds[otherSample] = kinds;
			}
		}
		else
		{
			tiles[tile].kinds[sample] = kinds;
		}
	};

	// It ends: every change leaves one sample less with two kinds, or one of a kind that there is more of.
	for (bool isDone{ false }; !isDone;)
	{
		isDone = true;

		for (uint32_t tile{ 0u }; tile < tiles.size(); ++tile)
		{
			for (uint32_t quad{ 0u }; quad < QuadsPerTile * QuadsPerTile && !tiles[tile].kinds.empty(); ++quad)
			{
				uint32_t const                first{ quad / QuadsPerTile * SamplesPerSide + quad % QuadsPerTile };
				std::array<uint32_t, 4> const corners{ first, first + 1u, first + SamplesPerSide, first + SamplesPerSide + 1u };
				SQuadKinds const              found{ GetQuadKinds(tiles[tile], corners) };

				if (found.numKinds > MaxKindsPerQuad && !IsHole(tiles[tile], quad % QuadsPerTile, quad / QuadsPerTile))
				{
					auto const     kinds{ std::span{ found.kinds }.first(found.numKinds) };
					uint32_t const common{ *std::ranges::min_element(kinds, {}, [&ranks](uint32_t const kind) { return ranks[kind]; }) };
					uint32_t       least{ common };
					uint32_t       amount{ 0u };

					for (uint32_t i{ 0u }; i < found.numKinds; ++i)
					{
						if (found.kinds[i] != common && (least == common || found.amounts[i] < amount))
						{
							least  = found.kinds[i];
							amount = found.amounts[i];
						}
					}

					for (uint32_t const corner : corners)
					{
						SKinds const   own{ UnpackKinds(tiles[tile].kinds[corner]) };
						uint32_t const beside{ (own.first == least) ? own.second : own.first };

						if (own.first == least || own.second == least)
						{
							set(tile, corner, PackKinds(SKinds{ .first = (beside == least) ? common : beside }));
						}
					}

					isDone = false;
				}
			}
		}
	}
}
} // namespace Tge::Terrain
