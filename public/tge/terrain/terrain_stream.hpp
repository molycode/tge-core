#pragma once

#include <tge/math/intersection.hpp>
#include <tge/non_copyable.hpp>
#include <tge/terrain/node_at.hpp>
#include <tge/terrain/terrain_stream_stats.hpp>
#include <tge/threading/job_group.hpp>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <map>
#include <vector>

namespace Tge::Terrain
{
class CHeightField;
class ITerrainSource;

// A ground of which main memory has what somebody has a need for: each of its users says which families it wants, all finer nodes of one, and they are read by jobs. What nobody wants
// any more stays until its room is needed. What is there is a field like any other, a new one whenever something came or went.
// For one thread, but for what its jobs do, and for one ground.
class CTerrainStream final : SNoCopyNoMove
{
public:

	static constexpr size_t DefaultMostBytes{ size_t{ 256u } * 1024u * 1024u };

	CTerrainStream() = default;
	~CTerrainStream() = default;

	// Of a source, whose coarsest level is read at once; what is there takes no more than about that many bytes, unless more is wanted. isEdited: its field is one that Edit takes.
	std::expected<void, std::string> Initialize(std::shared_ptr<ITerrainSource const> pSource, size_t mostBytes = DefaultMostBytes, bool isEdited = false);
	// Of a ground that is all there.
	void Initialize(std::shared_ptr<CHeightField const> pField);
	// For good.
	void Terminate();

	std::shared_ptr<CHeightField const> const& GetField() const { return m_pField; }

	uint32_t AddUser();
	void     RemoveUser(uint32_t user);

	// What a user has a need for from now on, by the node a family lies under, what matters most first. Whatever lies over it comes along.
	void Want(uint32_t user, std::span<uint32_t const> families);
	// The finest ground there is within these, m from the terrain's origin and whatever their heights.
	void WantFinest(uint32_t user, std::span<Math::CAABB const> boxes);
	// The same with all that an Edit of the tiles there goes by.
	void WantForEdit(uint32_t user, std::span<Math::CAABB const> boxes);

	// Once a frame: takes what has been read, starts what is missing and lets go of what has no room.
	void Update();

	// Whether all that a user wants is there, but for what cannot be read.
	bool HasAll(uint32_t user) const;

	// Whether a family is one that the source could not say anything of, or lies under such a one.
	bool IsUnreadable(uint32_t const family) const { return m_families[family].isUnreadable; }
	// Whether a user wants one of those: HasAll says nothing of them.
	bool WantsUnreadable(uint32_t user) const;

	// Makes an Edit of one of its fields the ground, or one from before an Edit: the nodes that are other ground than now. They stay from then on, so that it can be taken back.
	void Take(CHeightField const& edited);
	// The source is another from now on, which has the very ground of `saved`, one of its fields. Why not, where it does not; it is as before then.
	std::expected<void, std::string> SetSource(std::shared_ptr<ITerrainSource const> pSource, CHeightField const& saved, size_t mostBytes = DefaultMostBytes);
	// The nodes that are other ground than the source's, or than it began with where all was there.
	std::vector<uint32_t> GetEdited() const;

	STerrainStreamStats const& GetStats() const { return m_stats; }

private:

	struct SRead final
	{
		uint32_t                                       family{ 0u };
		std::expected<std::vector<SNodeAt>, std::string> nodes;
	};

	// What its jobs hold on to, whatever becomes of the stream.
	struct SShared final
	{
		std::shared_ptr<ITerrainSource const> pSource;
		std::shared_ptr<CHeightField const>   pIndex;    // the ground without samples
		bool                                  isEdited{ false };
		std::mutex                            mutex;
		std::vector<SRead>                    reads;     // guarded by it
	};

	static SRead ReadFamily(SShared const& shared, uint32_t family);

	std::vector<uint32_t> FindFamiliesIn(std::span<Math::CAABB const> boxes, int32_t nodesRound) const;
	CHeightField const& GetSaved() const { return (m_pShared != nullptr) ? *m_pShared->pIndex : *m_pBegun; }
	bool IsNodeThere(uint32_t node) const;
	bool IsMissing(uint32_t family) const;
	bool MayGo(uint32_t family) const;
	void AddWithAllOver(uint32_t family, std::vector<uint32_t>& outFamilies);
	void GiveUp(uint32_t family);
	void TakeReads(std::vector<SNodeAt>& outNodes);
	void StartReads();
	void MakeRoom(std::vector<SNodeAt>& outNodes);
	void Show(std::span<SNodeAt const> nodes);

	// Of the finer nodes under one.
	struct SFamily final
	{
		uint32_t wantedAt{ 0u };        // the update in which it was wanted last
		uint32_t mark{ 0u };            // AddWithAllOver's
		bool     isThere{ false };
		bool     isBeingRead{ false };
		bool     isUnreadable{ false };
		bool     isKept{ false };       // as somebody has edited it
	};

	std::shared_ptr<SShared>                  m_pShared;    // none where all is there
	std::shared_ptr<CHeightField const>       m_pField;
	std::shared_ptr<CHeightField const>       m_pBegun;    // with, where all is there
	std::map<uint32_t, std::vector<uint32_t>> m_users;      // the families that each wants, each after the one it lies under
	std::map<uint32_t, std::vector<SNodeAt>>  m_early;      // read before what lies over it, by family
	std::vector<SFamily>                      m_families;   // by node
	std::vector<uint32_t>                     m_present;    // those that are there
	uint32_t                                  m_mark{ 0u };
	uint32_t                                  m_update{ 1u };
	uint32_t                                  m_nextUser{ 1u };
	size_t                                    m_mostBytes{ DefaultMostBytes };
	STerrainStreamStats                       m_stats;
	Threading::CJobGroup                      m_jobs{ Threading::CJobGroup::SOfItsOwn{} };  // it is opened in a job, and outlives that
};

// One that is ended by the last who holds it. A stream of anybody else's is his to end, before it goes.
std::shared_ptr<CTerrainStream> MakeTerrainStream();

// All of a source's ground, on all cores. Why not, as the source says.
std::expected<std::shared_ptr<CHeightField const>, std::string> ReadWholeGround(ITerrainSource const& source, bool withFurthest);
// The field of a stream with what of the source's ground is missing in it, as one that Edit takes.
std::expected<std::shared_ptr<CHeightField const>, std::string> ReadMissingGround(ITerrainSource const& source, CHeightField const& field);
} // namespace Tge::Terrain
