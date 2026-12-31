#pragma once

#include <tge/terrain/terrain_index.hpp>
#include <tge/terrain/terrain_source.hpp>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace Tge::Terrain
{
class CHeightField;

// A ground that is all there, in a file's place.
class CFieldSource final : public ITerrainSource
{
public:

	explicit CFieldSource(std::shared_ptr<CHeightField const> pField);

	// Tge::Terrain::ITerrainSource
	STerrainIndex const& GetIndex() const override { return m_index; }
	std::expected<std::vector<SNodeSamples>, std::string> Read(uint32_t family, bool withFurthest) const override;
	// ~Tge::Terrain::ITerrainSource

	void     Break(uint32_t const family) { m_broken = family; }
	// As a file that was written without the part an edit goes by.
	void     LoseFurthest() { m_hasFurthest = false; }
	// What is coarser takes longer to be read, so that it comes after what lies under it.
	void     TurnRound() { m_isTurnedRound = true; }
	// Of families, in the order they were asked for.
	std::vector<uint32_t> GetReads() const;

private:

	std::shared_ptr<CHeightField const> m_pField;
	STerrainIndex                       m_index;
	std::optional<uint32_t>             m_broken;
	bool                                m_isTurnedRound{ false };
	bool                                m_hasFurthest{ true };
	mutable std::mutex                  m_mutex;
	mutable std::vector<uint32_t>       m_reads;  // guarded by it
};
} // namespace Tge::Terrain
