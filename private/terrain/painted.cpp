#include <tge/terrain/painted.hpp>

#include <tge/terrain/grid.hpp>
#include <tge/terrain/tile.hpp>

namespace Tge::Terrain
{
//////////////////////////////////////////////////////////////////////////
bool IsPainted(STile const& tile, uint32_t const sample)
{
	return !tile.painted.empty() && ((tile.painted[sample / 32u] >> (sample % 32u)) & 1u) != 0u;
}

//////////////////////////////////////////////////////////////////////////
void SetPainted(STile& tile, uint32_t const sample, bool const isPainted)
{
	if (isPainted && tile.painted.empty())
	{
		tile.painted.resize(PaintedWordsPerTile, 0u);
	}

	if (!tile.painted.empty())
	{
		uint32_t const bit{ 1u << (sample % 32u) };
		tile.painted[sample / 32u] = isPainted ? (tile.painted[sample / 32u] | bit) : (tile.painted[sample / 32u] & ~bit);
	}
}
} // namespace Tge::Terrain
