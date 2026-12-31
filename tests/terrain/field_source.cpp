#include "field_source.hpp"

#include <tge/index.hpp>
#include <tge/terrain/height_field.hpp>
#include <tge/terrain/level_gaps.hpp>
#include <tge/terrain/node.hpp>
#include <tge/terrain/node_samples.hpp>

#include <chrono>
#include <thread>
#include <utility>

namespace Tge::Terrain
{
//////////////////////////////////////////////////////////////////////////
CFieldSource::CFieldSource(std::shared_ptr<CHeightField const> pField)
	: m_pField{ std::move(pField) }, m_index{ m_pField->GetIndex() }
{
}

//////////////////////////////////////////////////////////////////////////
std::expected<std::vector<SNodeSamples>, std::string> CFieldSource::Read(uint32_t const family, bool const withFurthest) const
{
	std::expected<std::vector<SNodeSamples>, std::string> samples;

	{
		std::lock_guard const lock{ m_mutex };
		m_reads.emplace_back(family);
	}

	if (m_isTurnedRound && family != InvalidIndex)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds{ 3 } * m_pField->GetNode(family).tile.level);
	}

	auto const add = [&](uint32_t const node)
	{
		SNodeSamples& of{ samples->emplace_back(m_pField->GetSamples(node)) };

		if (of.pGaps != nullptr && !(withFurthest && m_hasFurthest))
		{
			of.pGaps = std::make_shared<SLevelGaps>(SLevelGaps{ .over = of.pGaps->over, .under = of.pGaps->under, .highest = {}, .lowest = {} });
		}
	};

	if (family == m_broken)
	{
		samples = std::unexpected{ "it is broken" };
	}
	else if (family == InvalidIndex)
	{
		for (uint32_t root{ m_pField->GetFirstRoot() }; root < m_pField->GetNodes().size(); ++root)
		{
			add(root);
		}
	}
	else
	{
		for (uint32_t const child : m_pField->GetNode(family).children)
		{
			if (child != InvalidIndex)
			{
				add(child);
			}
		}
	}

	return samples;
}

//////////////////////////////////////////////////////////////////////////
std::vector<uint32_t> CFieldSource::GetReads() const
{
	std::lock_guard const lock{ m_mutex };

	return m_reads;
}
} // namespace Tge::Terrain
