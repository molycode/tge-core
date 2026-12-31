#include <tge/terrain/terrain_stream.hpp>
#include <tge/assert.hpp>
#include <tge/logging/loggers.hpp>
#include <tge/math/functions.hpp>
#include <tge/terrain/height_field.hpp>
#include <tge/terrain/level_gaps.hpp>
#include <tge/terrain/node.hpp>
#include <tge/terrain/node_samples.hpp>
#include <tge/terrain/terrain_index.hpp>
#include <tge/terrain/terrain_source.hpp>
#include <tge/threading/parallel_for.hpp>
#include <algorithm>
#include <functional>
#include <iterator>
#include <ranges>
#include <tuple>
#include <utility>

namespace Tge::Terrain
{
namespace
{
// So many families are being read at a time at most: what matters most by now goes before what did when the camera was elsewhere.
constexpr uint32_t MostReads{ 64u };

// Over its room it goes back to this much of it, or something would go in every frame.
constexpr size_t RoomEighths{ 7u };

//////////////////////////////////////////////////////////////////////////
size_t GetNumBytes(SNode const& node)
{
	auto const sizeOf = [](auto const& part) { return std::as_bytes(std::span{ part }).size(); };

	size_t numBytes{ sizeOf(node.tile.heights) + sizeOf(node.tile.holes) + sizeOf(node.tile.kinds) + sizeOf(node.tile.painted) + sizeOf(node.normals) + sizeOf(node.givenEdges) };

	if (node.pGaps != nullptr)
	{
		numBytes += sizeOf(node.pGaps->over) + sizeOf(node.pGaps->under) + sizeOf(node.pGaps->highest) + sizeOf(node.pGaps->lowest);
	}

	return numBytes;
}

//////////////////////////////////////////////////////////////////////////
std::shared_ptr<SNode> CopyWithoutSamples(SNode const& node)
{
	auto pNode{ std::make_shared<SNode>() };

	pNode->tile.place   = node.tile.place;
	pNode->tile.level   = node.tile.level;
	pNode->edition      = node.edition;
	pNode->patches      = node.patches;
	pNode->children     = node.children;
	pNode->parent       = node.parent;
	pNode->lowest       = node.lowest;
	pNode->highest      = node.highest;
	pNode->error        = node.error;
	pNode->coarserSides = node.coarserSides;
	pNode->isLeaf       = node.isLeaf;

	return pNode;
}

//////////////////////////////////////////////////////////////////////////
size_t GetNumBytes(std::span<SNodeAt const> const nodes)
{
	return std::ranges::fold_left(nodes, size_t{ 0u }, [](size_t const sum, SNodeAt const& at) { return sum + GetNumBytes(*at.pNode); });
}

//////////////////////////////////////////////////////////////////////////
// The coarsest level's for InvalidIndex.
std::vector<uint32_t> FindFamily(CHeightField const& field, uint32_t const family)
{
	std::vector<uint32_t> nodes;

	if (family == InvalidIndex)
	{
		nodes.assign_range(std::views::iota(field.GetFirstRoot(), static_cast<uint32_t>(field.GetNodes().size())));
	}
	else
	{
		std::ranges::copy_if(field.GetNode(family).children, std::back_inserter(nodes), [](uint32_t const child) { return child != InvalidIndex; });
	}

	return nodes;
}

//////////////////////////////////////////////////////////////////////////
float GetWidth(CHeightField const& field, uint32_t const node)
{
	return field.GetSpacing() * static_cast<float>(QuadsPerTile << field.GetNode(node).tile.level);
}

//////////////////////////////////////////////////////////////////////////
// Of whatever heights.
Math::CAABB GetBox(CHeightField const& field, uint32_t const node)
{
	float const      width{ GetWidth(field, node) };
	Math::Vec2 const least{ Math::Vec2{ field.GetNode(node).tile.place } * width };

	return Math::CAABB{ Math::Vec3{ least.x, 0.0f, least.y }, Math::Vec3{ least.x + width, 0.0f, least.y + width } };
}

//////////////////////////////////////////////////////////////////////////
bool IsWithin(std::span<Math::CAABB const> const boxes, CHeightField const& field, uint32_t const node, float const round)
{
	Math::CAABB const own{ GetBox(field, node) };

	return std::ranges::any_of(boxes, [&own, round](Math::CAABB const& box)
	{
		return box.min.x - round <= own.max.x && box.max.x + round >= own.min.x && box.min.z - round <= own.max.z && box.max.z + round >= own.min.z;
	});
}

//////////////////////////////////////////////////////////////////////////
// index: the source's ground without samples.
std::expected<std::vector<SNodeAt>, std::string> ReadNodes(ITerrainSource const& source, CHeightField const& index, uint32_t const family, bool const withFurthest)
{
	std::vector<uint32_t> const                      indices{ FindFamily(index, family) };
	std::expected<std::vector<SNodeAt>, std::string> nodes;

	std::expected<std::vector<SNodeSamples>, std::string> samples{ source.Read(family, withFurthest) };

	if (samples.has_value() && samples->size() == indices.size())
	{
		for (size_t i{ 0u }; i < indices.size() && nodes.has_value(); ++i)
		{
			std::expected<std::shared_ptr<SNode>, std::string> made{ index.MakeNode(indices[i], std::move((*samples)[i])) };

			if (made.has_value() && withFurthest && (*made)->pGaps != nullptr && ((*made)->pGaps->highest.empty() || (*made)->pGaps->lowest.empty()))
			{
				nodes = std::unexpected{ "it lacks what an edit of the ground goes by" };
			}
			else if (made.has_value())
			{
				nodes->emplace_back(indices[i], std::move(*made));
			}
			else
			{
				nodes = std::unexpected{ std::move(made.error()) };
			}
		}
	}
	else
	{
		nodes = std::unexpected{ samples.has_value() ? std::format("{} nodes were read where there are {}", samples->size(), indices.size()) : std::move(samples.error()) };
	}

	return nodes;
}

//////////////////////////////////////////////////////////////////////////
// The families of a field that lack their samples.
std::vector<uint32_t> FindMissing(CHeightField const& field)
{
	std::vector<uint32_t> families;

	if (!HasSamples(field.GetNode(field.GetFirstRoot())))
	{
		families.emplace_back(InvalidIndex);
	}

	std::ranges::copy_if(std::views::iota(0u, static_cast<uint32_t>(field.GetNodes().size())), std::back_inserter(families), [&field](uint32_t const node) { return !field.GetNode(node).isLeaf && !field.HasFamily(node); });

	return families;
}

//////////////////////////////////////////////////////////////////////////
// The field with these, on all cores.
std::expected<std::shared_ptr<CHeightField const>, std::string> ReadFamilies(ITerrainSource const& source, CHeightField const& field, std::vector<uint32_t> const& families, bool const withFurthest)
{
	std::vector<std::expected<std::vector<SNodeAt>, std::string>> read(families.size(), std::unexpected{ "the job that reads it was called off" });
	Threading::ParallelFor(0u, static_cast<uint32_t>(families.size()), [&](uint32_t const i) { read[i] = ReadNodes(source, field, families[i], withFurthest); }, 1u);

	auto const           failed{ std::ranges::find_if(read, [](auto const& nodes) { return !nodes.has_value(); }) };
	std::vector<SNodeAt> all;

	for (auto& nodes : read)
	{
		std::ranges::move(nodes.value_or(std::vector<SNodeAt>{}), std::back_inserter(all));
	}

	std::expected<std::shared_ptr<CHeightField const>, std::string> result;

	if (failed == read.end())
	{
		result = field.WithNodes(all);
	}
	else
	{
		result = std::unexpected{ failed->error() };
	}

	return result;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CTerrainStream::Initialize(std::shared_ptr<ITerrainSource const> pSource, size_t const mostBytes, bool const isEdited)
{
	auto                             pIndex{ std::make_shared<CHeightField>() };
	std::expected<void, std::string> result{ pIndex->Initialize(pSource->GetIndex()) };

	if (result.has_value())
	{
		std::expected<std::vector<SNodeAt>, std::string> const roots{ ReadNodes(*pSource, *pIndex, InvalidIndex, isEdited) };

		if (roots.has_value())
		{
			m_pShared           = std::make_shared<SShared>();
			m_pShared->pSource  = std::move(pSource);
			m_pShared->isEdited = isEdited;
			m_pField            = pIndex->WithNodes(*roots);
			m_pShared->pIndex   = std::move(pIndex);
			m_mostBytes         = mostBytes;
			m_stats.numBytes    = GetNumBytes(*roots);
			m_families.resize(m_pField->GetNodes().size());
		}
		else
		{
			result = std::unexpected{ roots.error() };
		}
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::Initialize(std::shared_ptr<CHeightField const> pField)
{
	m_pField = std::move(pField);
	m_pBegun = m_pField;
	m_families.resize(m_pField->GetNodes().size());

	for (uint32_t i{ 0u }; i < m_families.size(); ++i)
	{
		m_stats.numBytes += GetNumBytes(m_pField->GetNode(i));

		if (!m_pField->GetNode(i).isLeaf)
		{
			m_families[i].isThere = true;
			m_present.emplace_back(i);
		}
	}

	m_stats.numFamilies = static_cast<uint32_t>(m_present.size());
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::Terminate()
{
	m_jobs.Cancel();
	m_jobs.Wait();
	m_pShared.reset();
	m_pField.reset();
	m_pBegun.reset();
	m_users.clear();
	m_early.clear();
}

//////////////////////////////////////////////////////////////////////////
uint32_t CTerrainStream::AddUser()
{
	m_users.emplace(m_nextUser, std::vector<uint32_t>{});

	return m_nextUser++;
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::RemoveUser(uint32_t const user)
{
	m_users.erase(user);
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::Want(uint32_t const user, std::span<uint32_t const> const families)
{
	std::vector<uint32_t>& wanted{ m_users.at(user) };
	wanted.clear();
	++m_mark;
	std::ranges::for_each(families, [this, &wanted](uint32_t const family) { AddWithAllOver(family, wanted); });
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::WantFinest(uint32_t const user, std::span<Math::CAABB const> const boxes)
{
	Want(user, FindFamiliesIn(boxes, 0));
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::WantForEdit(uint32_t const user, std::span<Math::CAABB const> const boxes)
{
	// From wherever in a tile a box lies that is as far as Edit asks from the whole of it.
	std::vector<uint32_t> families{ FindFamiliesIn(boxes, CHeightField::NodesRoundAnEdit) };

	// And at a tile's corners others of any size meet it.
	float const              rounding{ 0.25f * m_pField->GetSpacing() };
	std::vector<Math::CAABB> tiles;

	std::vector<uint32_t> over{ FindFamiliesIn(boxes, 0) };
	over.emplace_back(InvalidIndex);

	for (uint32_t const family : over)
	{
		for (uint32_t const node : FindFamily(*m_pField, family))
		{
			if (m_pField->GetNode(node).isLeaf && IsWithin(boxes, *m_pField, node, 0.0f))
			{
				Math::CAABB const box{ GetBox(*m_pField, node) };
				tiles.emplace_back(box.min - rounding, box.max + rounding);
			}
		}
	}

	families.append_range(FindFamiliesIn(tiles, 0));
	Want(user, families);
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::Update()
{
	if (m_pShared != nullptr)
	{
		++m_update;

		for (uint32_t const family : m_users | std::views::values | std::views::join)
		{
			m_families[family].wantedAt = m_update;
		}

		// One after the other: what has just come may be what goes.
		std::vector<SNodeAt> come;
		std::vector<SNodeAt> gone;
		TakeReads(come);
		Show(come);
		MakeRoom(gone);
		Show(gone);
		StartReads();

		m_stats.numFamilies = static_cast<uint32_t>(m_present.size());
	}
}

//////////////////////////////////////////////////////////////////////////
bool CTerrainStream::HasAll(uint32_t const user) const
{
	return std::ranges::none_of(m_users.at(user), [this](uint32_t const family) { return IsMissing(family); });
}

//////////////////////////////////////////////////////////////////////////
bool CTerrainStream::WantsUnreadable(uint32_t const user) const
{
	return std::ranges::any_of(m_users.at(user), [this](uint32_t const family) { return m_families[family].isUnreadable; });
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::Take(CHeightField const& edited)
{
	std::vector<SNodeAt>        nodes;
	std::vector<uint32_t> const changed{ m_pField->FindUnshared(edited) };

	// What of it was read by somebody else, and never here.
	auto const bring = [&](uint32_t const family)
	{
		m_families[family].isThere      = true;
		m_families[family].isUnreadable = false;
		m_present.emplace_back(family);

		for (uint32_t const node : FindFamily(edited, family))
		{
			TGE_ASSERT(HasSamples(edited.GetNode(node)), "ground comes with an edit that has not all of a family");
			nodes.emplace_back(edited.GetNodeAt(node));
			m_stats.numBytes += GetNumBytes(*nodes.back().pNode);
		}
	};

	for (uint32_t const index : changed)
	{
		SNodeAt const at{ edited.GetNodeAt(index) };
		TGE_ASSERT(HasSamples(*at.pNode), "ground was edited that is not there");

		if (HasSamples(m_pField->GetNode(index)))
		{
			nodes.emplace_back(at);
			m_stats.numBytes += GetNumBytes(*at.pNode) - GetNumBytes(m_pField->GetNode(index));
		}

		uint64_t const own{ GetSaved().GetNode(index).edition };
		m_stats.numEdited += ((at.pNode->edition != own) ? 1u : 0u) - ((m_pField->GetNode(index).edition != own) ? 1u : 0u);

		for (uint32_t family{ edited.GetNode(index).parent }; family != InvalidIndex; family = edited.GetNode(family).parent)
		{
			m_families[family].isKept = true;

			if (!m_families[family].isThere)
			{
				bring(family);
			}
		}
	}

	m_pField = m_pField->WithNodes(nodes);
}

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::string> CTerrainStream::SetSource(std::shared_ptr<ITerrainSource const> pSource, CHeightField const& saved, size_t const mostBytes)
{
	auto                             pIndex{ std::make_shared<CHeightField>() };
	STerrainIndex const&             index{ pSource->GetIndex() };
	std::expected<void, std::string> result;

	if (index.nodes == saved.GetIndex().nodes)
	{
		result = pIndex->Initialize(index, saved);
	}
	else
	{
		result = std::unexpected{ "it holds another ground" };
	}

	return result.transform([&]
	{
		// What is being read is asked for again, of the new one.
		m_jobs.Wait();

		m_pShared           = std::make_shared<SShared>();
		m_pShared->pSource  = std::move(pSource);
		m_pShared->isEdited = true;
		m_pShared->pIndex   = std::move(pIndex);
		m_mostBytes         = mostBytes;

		m_pBegun.reset();
		m_stats.numBeingRead  = 0u;
		m_stats.numUnreadable = 0u;

		for (SFamily& family : m_families)
		{
			family.isBeingRead  = false;
			family.isUnreadable = false;
		}

		m_stats.numEdited = static_cast<uint32_t>(GetEdited().size());
	});
}

//////////////////////////////////////////////////////////////////////////
std::vector<uint32_t> CTerrainStream::GetEdited() const
{
	return m_pField->FindUnshared(GetSaved());
}

//////////////////////////////////////////////////////////////////////////
CTerrainStream::SRead CTerrainStream::ReadFamily(SShared const& shared, uint32_t const family)
{
	return SRead{ .family = family, .nodes = ReadNodes(*shared.pSource, *shared.pIndex, family, shared.isEdited) };
}

//////////////////////////////////////////////////////////////////////////
// nodesRound: of each level's nodes as many more to every side.
std::vector<uint32_t> CTerrainStream::FindFamiliesIn(std::span<Math::CAABB const> const boxes, int32_t const nodesRound) const
{
	std::vector<uint32_t> families;
	std::vector<uint32_t> open{ FindFamily(*m_pField, InvalidIndex) };

	for (size_t next{ 0u }; next < open.size(); ++next)
	{
		uint32_t const node{ open[next] };
		float const    round{ static_cast<float>(nodesRound) * 0.5f * GetWidth(*m_pField, node) };

		if (!m_pField->GetNode(node).isLeaf && IsWithin(boxes, *m_pField, node, round))
		{
			families.emplace_back(node);
			open.append_range(FindFamily(*m_pField, node));
		}
	}

	return families;
}

//////////////////////////////////////////////////////////////////////////
bool CTerrainStream::IsNodeThere(uint32_t const node) const
{
	uint32_t const over{ m_pField->GetNode(node).parent };

	return over == InvalidIndex || m_families[over].isThere;
}

//////////////////////////////////////////////////////////////////////////
bool CTerrainStream::IsMissing(uint32_t const family) const
{
	return !m_families[family].isThere && !m_families[family].isUnreadable;
}

//////////////////////////////////////////////////////////////////////////
// Not while it is wanted, or ground that is only here.
bool CTerrainStream::MayGo(uint32_t const family) const
{
	return m_families[family].wantedAt != m_update && !m_families[family].isKept;
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::AddWithAllOver(uint32_t const family, std::vector<uint32_t>& outFamilies)
{
	size_t const first{ outFamilies.size() };

	for (uint32_t over{ family }; over != InvalidIndex && m_families[over].mark != m_mark; over = m_pField->GetNode(over).parent)
	{
		if (!m_pField->GetNode(over).isLeaf)
		{
			outFamilies.emplace_back(over);
		}

		m_families[over].mark = m_mark;
	}

	std::ranges::reverse(std::span{ outFamilies }.subspan(first));
}

//////////////////////////////////////////////////////////////////////////
// With all under it, which can never be drawn over it.
void CTerrainStream::GiveUp(uint32_t const family)
{
	std::vector<uint32_t> open{ family };

	while (!open.empty())
	{
		uint32_t const next{ open.back() };
		open.pop_back();

		if (!m_pField->GetNode(next).isLeaf)
		{
			m_families[next].isUnreadable = true;
			m_early.erase(next);
			open.append_range(FindFamily(*m_pField, next));
		}
	}
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::Show(std::span<SNodeAt const> const nodes)
{
	if (!nodes.empty())
	{
		m_pField = m_pField->WithNodes(nodes);
	}
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::TakeReads(std::vector<SNodeAt>& outNodes)
{
	std::vector<SRead> reads;

	{
		std::lock_guard const lock{ m_pShared->mutex };
		reads.swap(m_pShared->reads);
	}

	for (SRead& read : reads)
	{
		m_families[read.family].isBeingRead = false;
		--m_stats.numBeingRead;

		if (read.nodes.has_value())
		{
			++m_stats.numReadEver;

			if (!m_families[read.family].isUnreadable)
			{
				m_early.emplace(read.family, std::move(*read.nodes));
			}
		}
		else if (!m_families[read.family].isThere)
		{
			GiveUp(read.family);
			++m_stats.numUnreadable;
			gLog.Error("A part of a terrain cannot be read, and stays coarser: {}", read.nodes.error());
		}
	}

	// A coarser level's nodes come after the finer ones', so backwards each is met before what lies under it.
	for (auto next{ m_early.end() }; next != m_early.begin();)
	{
		--next;
		auto& [family, nodes]{ *next };
		// It may have come with an edit since.
		bool const isDone{ IsNodeThere(family) };

		if (isDone && !m_families[family].isThere)
		{
			m_families[family].isThere = true;
			m_present.emplace_back(family);
			m_stats.numBytes += GetNumBytes(nodes);
			std::ranges::move(nodes, std::back_inserter(outNodes));
		}

		if (isDone || m_families[family].wantedAt != m_update)
		{
			next = m_early.erase(next);
		}
	}
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::StartReads()
{
	size_t mostWanted{ 0u };
	m_stats.numLeft = 0u;

	for (std::vector<uint32_t> const& families : m_users | std::views::values)
	{
		mostWanted = Math::Max(mostWanted, families.size());
	}

	// By turns, so that no user waits for all that another wants.
	for (size_t i{ 0u }; i < mostWanted; ++i)
	{
		for (std::vector<uint32_t> const& families : m_users | std::views::values)
		{
			if (i < families.size() && IsMissing(families[i]))
			{
				uint32_t const family{ families[i] };
				++m_stats.numLeft;

				if (!m_families[family].isBeingRead && !m_early.contains(family) && m_stats.numBeingRead < MostReads)
				{
					m_families[family].isBeingRead = true;
					++m_stats.numBeingRead;

					m_jobs.SubmitJob([pShared = m_pShared, family]()
					{
						SRead read{ ReadFamily(*pShared, family) };

						std::lock_guard const lock{ pShared->mutex };
						pShared->reads.emplace_back(std::move(read));
					});
				}
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////////
void CTerrainStream::MakeRoom(std::vector<SNodeAt>& outNodes)
{
	if (m_stats.numBytes > m_mostBytes)
	{
		// What lies over a family was wanted whenever that was, is an edit's if that is, and comes after it in the field: so it goes later.
		std::ranges::sort(m_present, {}, [this](uint32_t const family) { return std::pair{ m_families[family].wantedAt, family }; });

		for (uint32_t const family : m_present)
		{
			if (m_stats.numBytes <= m_mostBytes / 8u * RoomEighths || m_families[family].wantedAt == m_update)
			{
				break;
			}

			if (MayGo(family))
			{
				for (uint32_t const node : FindFamily(*m_pField, family))
				{
					TGE_ASSERT(!m_families[node].isThere, "ground goes before the finer ground under it");
					m_stats.numBytes -= GetNumBytes(m_pField->GetNode(node));
					outNodes.emplace_back(node, CopyWithoutSamples(m_pField->GetNode(node)));
				}

				m_families[family].isThere = false;
			}
		}

		std::erase_if(m_present, [this](uint32_t const family) { return !m_families[family].isThere; });
	}
}

//////////////////////////////////////////////////////////////////////////
std::shared_ptr<CTerrainStream> MakeTerrainStream()
{
	return std::shared_ptr<CTerrainStream>{ new CTerrainStream{}, [](CTerrainStream* const pStream)
	{
		pStream->Terminate();
		delete pStream;
	} };
}

//////////////////////////////////////////////////////////////////////////
std::expected<std::shared_ptr<CHeightField const>, std::string> ReadWholeGround(ITerrainSource const& source, bool const withFurthest)
{
	CHeightField index;

	return index.Initialize(source.GetIndex()).and_then([&] { return ReadFamilies(source, index, FindMissing(index), withFurthest); });
}

//////////////////////////////////////////////////////////////////////////
std::expected<std::shared_ptr<CHeightField const>, std::string> ReadMissingGround(ITerrainSource const& source, CHeightField const& field)
{
	return ReadFamilies(source, field, FindMissing(field), true);
}
} // namespace Tge::Terrain
