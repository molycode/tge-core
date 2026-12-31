#include "dab.hpp"
#include "field_source.hpp"
#include "ground.hpp"
#include "same_ground.hpp"

#include <tge/index.hpp>
#include <tge/init/init.hpp>
#include <tge/math/constants.hpp>
#include <tge/terrain/height_field.hpp>
#include <tge/terrain/node.hpp>
#include <tge/terrain/node_at.hpp>
#include <tge/terrain/terrain_data.hpp>
#include <tge/terrain/terrain_stream.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <ranges>
#include <span>
#include <thread>
#include <utility>
#include <vector>

namespace Tge::Terrain
{
namespace
{
constexpr int32_t TilesPerSide{ 16 };
constexpr size_t  MiB{ 1024u * 1024u };

//////////////////////////////////////////////////////////////////////////
STerrainData MakeHills()
{
	std::vector<STilePlace> places;

	for (int32_t i{ 0 }; i < TilesPerSide * TilesPerSide; ++i)
	{
		places.emplace_back(Math::IVec2{ i % TilesPerSide, i / TilesPerSide } - TilesPerSide / 2);
	}

	return MakeTerrain(GetHills, places);
}

//////////////////////////////////////////////////////////////////////////
Math::CAABB GetBoxAt(Math::Vec2 const& place, float const radius)
{
	return Math::CAABB{ Math::Vec3{ place.x - radius, -1'000.0f, place.y - radius }, Math::Vec3{ place.x + radius, 1'000.0f, place.y + radius } };
}

//////////////////////////////////////////////////////////////////////////
// Of a node all finer ones or none, and none without what lies over it.
bool IsCutWell(CHeightField const& field)
{
	return std::ranges::all_of(field.GetNodes(), [&field](SNode const& node)
	{
		auto const hasSamples = [&field](uint32_t const child) { return child == InvalidIndex || HasSamples(field.GetNode(child)); };
		auto const hasNone    = [&field](uint32_t const child) { return child == InvalidIndex || !HasSamples(field.GetNode(child)); };

		return std::ranges::all_of(node.children, hasNone) || (HasSamples(node) && std::ranges::all_of(node.children, hasSamples));
	});
}

// 1 km a side in 256 tiles, whose samples and normals are 16 MiB with the coarser levels' and their gaps' some 32.
class CTerrainStreamTest : public ::testing::Test
{
protected:

	static void SetUpTestSuite()
	{
		Tge::Initialize();
		pWhole = MakeField(MakeHills());
	}

	static void TearDownTestSuite()
	{
		pWhole.reset();
		Tge::Terminate();
	}

	void Open(size_t const mostBytes)
	{
		m_pSource = std::make_shared<CFieldSource>(pWhole);
		ASSERT_TRUE(m_stream.Initialize(m_pSource, mostBytes, true).has_value());
		m_user = m_stream.AddUser();
	}

	void TearDown() override
	{
		m_stream.Terminate();
	}

	// Frames until all is there.
	void Wait()
	{
		for (uint32_t i{ 0u }; i < 10'000u && (i < 2u || !m_stream.HasAll(m_user)); ++i)
		{
			m_stream.Update();
			ASSERT_TRUE(IsCutWell(*m_stream.GetField()));
			std::this_thread::sleep_for(std::chrono::microseconds{ 200 });
		}

		ASSERT_TRUE(m_stream.HasAll(m_user));
	}

	void Look(Math::Vec2 const& place, float const radius)
	{
		m_stream.WantFinest(m_user, std::array{ GetBoxAt(place, radius) });
		Wait();
	}

	static std::shared_ptr<CHeightField const> pWhole;

	std::shared_ptr<CFieldSource> m_pSource;
	CTerrainStream                m_stream;
	uint32_t                      m_user{ 0u };
};

std::shared_ptr<CHeightField const> CTerrainStreamTest::pWhole;
} // namespace

//////////////////////////////////////////////////////////////////////////
// Negative controls: TakeReads that lets go of what was read before what lies over it, or takes it; Want without what lies over a family.
TEST_F(CTerrainStreamTest, WhatIsWantedComesWhateverOrderItIsReadIn)
{
	Open(1'000u * MiB);

	std::vector<uint32_t> finest;
	std::ranges::copy_if(std::views::iota(0u, pWhole->GetFirstRoot()), std::back_inserter(finest), [](uint32_t const node) { return pWhole->GetNode(node).tile.level == 1u; });
	std::ranges::shuffle(finest, std::mt19937{ 3u });

	m_pSource->TurnRound();
	m_stream.Want(m_user, finest);
	Wait();

	uint32_t const numFamilies{ static_cast<uint32_t>(std::ranges::count_if(pWhole->GetNodes(), [](SNode const& node) { return !node.isLeaf; })) };
	EXPECT_EQ(m_pSource->GetReads().size(), 1u + numFamilies) << "each once, and the coarsest level";

	EXPECT_EQ(CountDifferent(*m_stream.GetField(), *pWhole), 0u);
}

//////////////////////////////////////////////////////////////////////////
// Negative controls: FindHeight and Raycast that say no error; that go by the source's coarsest level where finer ground is there.
TEST_F(CTerrainStreamTest, AnAnswerSaysHowFarOffTheFinestGroundMayBe)
{
	Open(1'000u * MiB);
	Math::Vec2 const at{ 100.0f, -60.0f };
	Look(at, 20.0f);

	CHeightField const&                   field{ *m_stream.GetField() };
	std::mt19937                          random{ 5u };
	std::uniform_real_distribution<float> within{ -500.0f, 500.0f };
	uint32_t                              numCoarser{ 0u };
	uint32_t                              numWrong{ 0u };

	for (uint32_t i{ 0u }; i < 5'000u; ++i)
	{
		Math::Vec2 const     place{ within(random), within(random) };
		SGroundHeight const  height{ field.FindHeight(place).value() };
		SGroundHeight const  finest{ pWhole->FindHeight(place).value() };
		SRayHit const        hit{ field.Raycast(Math::SRay{ .origin = Math::Vec3{ place.x, 500.0f, place.y }, .direction = -Math::Vec3Up }, 1'000.0f).value() };

		numCoarser += (height.error > 0.0f) ? 1u : 0u;
		numWrong   += (std::abs(height.height - finest.height) > height.error + 1.0e-3f) ? 1u : 0u;
		numWrong   += (std::abs(500.0f - hit.distance - height.height) > 1.0e-3f || hit.error != height.error) ? 1u : 0u;
	}

	EXPECT_EQ(numWrong, 0u);
	EXPECT_GT(numCoarser, 4'000u);
	EXPECT_EQ(field.FindHeight(at).value().error, 0.0f);
	EXPECT_EQ(field.FindHeight(at).value().height, pWhole->FindHeight(at).value().height);
}

//////////////////////////////////////////////////////////////////////////
// Negative controls: MakeRoom that lets go of nothing; of the patches too.
TEST_F(CTerrainStreamTest, AFlightOverAllOfItTakesNoMoreThanItsRoom)
{
	constexpr size_t Room{ 12u * MiB };
	Open(Room);

	for (float x{ -480.0f }; x <= 480.0f; x += 40.0f)
	{
		Math::Vec2 const at{ x, 0.5f * x };
		Look(at, 30.0f);

		ASSERT_LE(m_stream.GetStats().numBytes, Room);
		ASSERT_EQ(m_stream.GetField()->FindHeight(at).value().error, 0.0f);
	}

	uint64_t const numRead{ m_stream.GetStats().numReadEver };
	Look(Math::Vec2{ 480.0f, 240.0f }, 30.0f);
	EXPECT_EQ(m_stream.GetStats().numReadEver, numRead) << "what is there is not read again";

	// What went first is known still by its patches, as a card draws it from its own memory.
	uint32_t const first{ pWhole->FindNode(0u, Math::IVec2{ -TilesPerSide / 2, -TilesPerSide / 4 }) };
	SNode const&   gone{ m_stream.GetField()->GetNode(first) };
	ASSERT_FALSE(HasSamples(gone));
	EXPECT_TRUE(std::ranges::equal(gone.patches, pWhole->GetNode(first).patches, [](SPatch const& one, SPatch const& other) { return one.lowest == other.lowest && one.highest == other.highest; }));
}

//////////////////////////////////////////////////////////////////////////
// Negative control: MakeRoom that lets go of what is wanted.
TEST_F(CTerrainStreamTest, WhatIsWantedIsThereThoughItHasNoRoom)
{
	Open(1u * MiB);
	Look(Math::Vec2{ 0.0f }, 100.0f);
	EXPECT_GT(m_stream.GetStats().numBytes, 1u * MiB);

	uint64_t const numRead{ m_stream.GetStats().numReadEver };
	Wait();
	EXPECT_EQ(m_stream.GetStats().numReadEver, numRead);
	EXPECT_EQ(m_stream.GetField()->FindHeight(Math::Vec2{ 90.0f }).value().error, 0.0f);
}

//////////////////////////////////////////////////////////////////////////
// Negative controls: MayGo that asks for no edition; Take that asks for no news.
TEST_F(CTerrainStreamTest, EditedGroundStaysAndCanBeTakenBackHoweverFarOffOneWas)
{
	constexpr size_t Room{ 12u * MiB };
	Open(Room);
	std::array const brush{ GetBoxAt(Math::Vec2{ -300.0f }, 10.0f) };
	m_stream.WantForEdit(m_user, brush);
	Wait();

	std::shared_ptr<CHeightField const> const pBefore{ m_stream.GetField() };
	STerrainData                              data{ MakeHills() };
	std::vector<STile> const                  tiles{ Apply(data, SDab{ .centre = Math::IVec2{ -600 }, .radius = 20, .lift = 500 }) };
	auto const                                edited{ pBefore->Edit(std::vector<STile>{ tiles }) };
	ASSERT_TRUE(edited.has_value()) << edited.error();

	m_stream.Take(**edited);
	EXPECT_GT(m_stream.GetStats().numEdited, 0u);

	std::shared_ptr<CHeightField const> const pAll{ pWhole->Edit(std::vector<STile>{ tiles }).value() };
	std::vector<uint32_t> const               changed{ pAll->FindUnshared(*pWhole) };
	auto const isEditThere = [&]
	{
		return std::ranges::all_of(changed, [&](uint32_t const node) { return IsTheSame(m_stream.GetField()->GetNode(node), pAll->GetNode(node)); });
	};

	EXPECT_TRUE(isEditThere());

	for (float x{ -200.0f }; x <= 480.0f; x += 40.0f)
	{
		Look(Math::Vec2{ x }, 30.0f);
		ASSERT_TRUE(isEditThere());
	}

	std::shared_ptr<CHeightField const> const pEdited{ m_stream.GetField() };
	m_stream.Take(*pBefore);
	EXPECT_EQ(m_stream.GetStats().numEdited, 0u);
	EXPECT_TRUE(std::ranges::all_of(changed, [&](uint32_t const node) { return IsTheSame(m_stream.GetField()->GetNode(node), pWhole->GetNode(node)); }));

	for (float x{ -480.0f }; x <= 480.0f; x += 40.0f)
	{
		Look(Math::Vec2{ x, -x }, 30.0f);
	}

	m_stream.Take(*pEdited);
	EXPECT_TRUE(isEditThere()) << "made again";
}

//////////////////////////////////////////////////////////////////////////
// Saved while it goes on being edited: what the file has by now is no edit, whatever it was, and the rest is read of it.
// Negative controls: SetSource that asks for the same tiles alone; SetSource that gives the new source's nodes editions of their own; that leaves the old one's reads marked as under way.
TEST_F(CTerrainStreamTest, WhatWasSavedIsTheSourcesFromThenOn)
{
	Open(1'000u * MiB);
	m_stream.WantForEdit(m_user, std::array{ GetBoxAt(Math::Vec2{ -300.0f }, 10.0f) });
	Wait();

	STerrainData             data{ MakeHills() };
	std::vector<STile> const first{ Apply(data, SDab{ .centre = Math::IVec2{ -600 }, .radius = 20, .lift = 500 }) };
	std::vector<STile> const second{ Apply(data, SDab{ .centre = Math::IVec2{ -590 }, .radius = 20, .lift = 300 }) };
	m_stream.Take(*m_stream.GetField()->Edit(std::vector<STile>{ first }).value());

	std::shared_ptr<CHeightField const> const pSaved{ m_stream.GetField() };
	auto const                                pFile{ std::make_shared<CFieldSource>(pWhole->Edit(std::vector<STile>{ first }).value()) };

	// Something is on its way from the old one.
	m_stream.WantFinest(m_user, std::array{ GetBoxAt(Math::Vec2{ 300.0f }, 60.0f) });
	m_stream.Update();
	m_stream.Take(*m_stream.GetField()->Edit(std::vector<STile>{ second }).value());

	ASSERT_TRUE(m_stream.SetSource(pFile, *pSaved).has_value());
	EXPECT_EQ(m_stream.GetEdited(), m_stream.GetField()->FindUnshared(*pSaved));
	EXPECT_EQ(m_stream.GetStats().numEdited, m_stream.GetEdited().size());

	Wait();
	EXPECT_GT(pFile->GetReads().size(), 1u);
	std::shared_ptr<CHeightField const> const pAll{ ReadMissingGround(*pFile, *m_stream.GetField()).value() };
	EXPECT_EQ(CountDifferent(*pAll, *pWhole->Edit(std::vector<STile>{ first }).value()->Edit(std::vector<STile>{ second }).value()), 0u);

	m_stream.Take(*pSaved);
	EXPECT_TRUE(m_stream.GetEdited().empty());
	EXPECT_FALSE(m_stream.SetSource(std::make_shared<CFieldSource>(MakeField(MakeTerrain(GetHills, std::vector{ STilePlace{ Math::IVec2{ 0 } } }))), *pSaved).has_value()) << "another ground";
	EXPECT_FALSE(m_stream.SetSource(std::make_shared<CFieldSource>(pWhole), *pSaved).has_value()) << "as somebody else saved it";
}

//////////////////////////////////////////////////////////////////////////
// As one that goes over all of the ground, in a job of its own that read what it lacked.
// Negative controls: Take that brings the changed nodes alone; TakeReads that puts what comes late over them.
TEST_F(CTerrainStreamTest, AnEditBringsTheGroundItWasMadeOf)
{
	Open(1'000u * MiB);
	Look(Math::Vec2{ 300.0f }, 10.0f);

	STerrainData                              data{ MakeHills() };
	std::vector<STile> const                  tiles{ Apply(data, SDab{ .centre = Math::IVec2{ -600 }, .radius = 20, .lift = 500 }) };
	std::shared_ptr<CHeightField const> const pAll{ ReadMissingGround(*m_pSource, *m_stream.GetField()).value()->Edit(std::vector<STile>{ tiles }).value() };

	// The very ground is on its way.
	m_stream.WantFinest(m_user, std::array{ GetBoxAt(Math::Vec2{ -300.0f }, 10.0f) });
	m_stream.Update();
	m_stream.Take(*pAll);
	EXPECT_TRUE(IsCutWell(*m_stream.GetField()));
	EXPECT_EQ(m_stream.GetEdited(), pWhole->FindUnshared(*pWhole->Edit(std::vector<STile>{ tiles }).value()));
	Wait();

	EXPECT_EQ(CountDifferent(*ReadMissingGround(*m_pSource, *m_stream.GetField()).value(), *pWhole->Edit(std::vector<STile>{ tiles }).value()), 0u);
	EXPECT_LT(m_stream.GetStats().numFamilies, 40u) << "of 85";
}

//////////////////////////////////////////////////////////////////////////
// Negative control: SetSource that leaves the families of a ground that was all there as missing.
TEST_F(CTerrainStreamTest, GroundThatWasAllThereGoesOnceItIsSaved)
{
	m_stream.Initialize(pWhole);
	m_user = m_stream.AddUser();
	STerrainData data{ MakeHills() };
	m_stream.Take(*pWhole->Edit(Apply(data, SDab{ .centre = Math::IVec2{ -600 }, .radius = 20, .lift = 500 })).value());
	EXPECT_EQ(m_stream.GetEdited(), m_stream.GetField()->FindUnshared(*pWhole));
	EXPECT_FALSE(m_stream.GetEdited().empty());

	auto const pFile{ std::make_shared<CFieldSource>(m_stream.GetField()) };
	ASSERT_TRUE(m_stream.SetSource(pFile, *m_stream.GetField(), 12u * MiB).has_value());
	EXPECT_TRUE(m_stream.GetEdited().empty());

	size_t const before{ m_stream.GetStats().numBytes };
	Look(Math::Vec2{ 0.0f }, 30.0f);
	EXPECT_TRUE(pFile->GetReads().empty()) << "all of it was there";
	Look(Math::Vec2{ 300.0f }, 30.0f);
	EXPECT_LT(m_stream.GetStats().numBytes, before / 2u);
}

//////////////////////////////////////////////////////////////////////////
// Of tiles of two sizes too, wherever the dab lies in one.
// Negative controls: WantForEdit with one node round it; Edit that asks for no ground round it, which reads samples that are not there.
TEST_F(CTerrainStreamTest, AnEditGoesByTheGroundRoundItOrIsRefused)
{
	STerrainData data{ MakeHills() };

	// The tiles of a quarter are one of twice the size each.
	std::erase_if(data.tiles, [](STile const& tile) { return tile.place.x >= 0 && tile.place.y >= 0; });

	for (int32_t i{ 0 }; i < TilesPerSide; ++i)
	{
		data.tiles.emplace_back(MakeTile(GetHills, STilePlace{ .place = Math::IVec2{ i % 4, i / 4 }, .level = 1u }));
	}

	auto const pAll{ MakeField(data) };
	m_pSource = std::make_shared<CFieldSource>(pAll);
	ASSERT_TRUE(m_stream.Initialize(m_pSource, 1u, true).has_value());
	m_user = m_stream.AddUser();

	std::mt19937                           random{ 11u };
	std::uniform_int_distribution<int32_t> place{ -900, 900 };

	for (uint32_t i{ 0u }; i < 24u; ++i)
	{
		STerrainData       dabbed{ data };
		SDab const         dab{ .centre = Math::IVec2{ place(random), place(random) }, .radius = 6, .lift = 400 };
		std::vector<STile> tiles{ Apply(dabbed, dab) };
		Math::CAABB const  box{ GetBoxAt(Math::Vec2{ dab.centre } * Spacing, 3.0f) };

		m_stream.WantFinest(m_user, std::array{ box });
		Wait();
		EXPECT_FALSE(m_stream.GetField()->Edit(std::vector<STile>{ tiles }).has_value());

		m_stream.WantForEdit(m_user, std::array{ box });
		Wait();
		auto const edited{ m_stream.GetField()->Edit(std::vector<STile>{ tiles }) };
		ASSERT_TRUE(edited.has_value()) << edited.error();

		auto const pWholeEdited{ pAll->Edit(std::move(tiles)).value() };

		for (uint32_t const node : pWholeEdited->FindUnshared(*pAll))
		{
			ASSERT_TRUE(IsTheSame((*edited)->GetNode(node), pWholeEdited->GetNode(node)));
		}

		m_stream.Want(m_user, {});
		m_stream.Update();
	}
}

//////////////////////////////////////////////////////////////////////////
// Negative control: a family that could not be read left as missing.
TEST_F(CTerrainStreamTest, WhatCannotBeReadStaysCoarserAndIsNotAskedForAgain)
{
	Open(1'000u * MiB);
	uint32_t const broken{ pWhole->FindNode(1u, Math::IVec2{ 0 }) };
	m_pSource->Break(broken);

	Look(Math::Vec2{ 10.0f }, 5.0f);
	EXPECT_GT(m_stream.GetField()->FindHeight(Math::Vec2{ 10.0f }).value().error, 0.0f);
	EXPECT_EQ(m_stream.GetStats().numUnreadable, 1u);

	size_t const numReads{ m_pSource->GetReads().size() };

	for (uint32_t i{ 0u }; i < 10u; ++i)
	{
		m_stream.Update();
	}

	EXPECT_EQ(m_pSource->GetReads().size(), numReads);
}

//////////////////////////////////////////////////////////////////////////
// What lies under it can be read, and is of no use. Whoever waits for it would wait for ever, as the brush did, and a game for its terrain.
// Negative control: GiveUp that marks the family alone.
TEST_F(CTerrainStreamTest, NobodyWaitsForWhatLiesUnderGroundThatCannotBeRead)
{
	Open(1'000u * MiB);
	m_pSource->TurnRound();
	m_pSource->Break(pWhole->FindNode(3u, Math::IVec2{ 0 }));

	Look(Math::Vec2{ 10.0f }, 5.0f);
	EXPECT_TRUE(m_stream.WantsUnreadable(m_user));
	EXPECT_TRUE(m_stream.IsUnreadable(pWhole->FindNode(1u, Math::IVec2{ 0 })));
	EXPECT_EQ(m_stream.GetStats().numUnreadable, 1u);
	EXPECT_EQ(m_stream.GetStats().numLeft, 0u);

	Look(Math::Vec2{ -300.0f }, 5.0f);
	EXPECT_FALSE(m_stream.WantsUnreadable(m_user));
	EXPECT_EQ(m_stream.GetField()->FindHeight(Math::Vec2{ -300.0f }).value().error, 0.0f);
}

//////////////////////////////////////////////////////////////////////////
// Two that were opened of the same file are the same ground, and of a file that was changed what is other ground is known without its samples.
// Negative control: Initialize that counts an edition of its own.
TEST_F(CTerrainStreamTest, WhatAFileHoldsSaysWhichGroundIsAnother)
{
	STerrainIndex index{ pWhole->GetIndex() };
	index.contents.assign_range(std::views::iota(uint64_t{ 0u }, uint64_t{ index.nodes.size() }));

	CHeightField one;
	CHeightField same;
	CHeightField other;
	ASSERT_TRUE(one.Initialize(index).has_value());
	ASSERT_TRUE(same.Initialize(index).has_value());
	index.contents[7u] = 1'000'000u;
	ASSERT_TRUE(other.Initialize(index).has_value());

	EXPECT_TRUE(one.FindUnshared(same).empty());
	EXPECT_EQ(one.FindUnshared(other), std::vector<uint32_t>{ 7u });
	EXPECT_EQ(one.FindUnshared(*pWhole).size(), index.nodes.size()) << "whose nodes are counted";

	index.contents.pop_back();
	EXPECT_FALSE(CHeightField{}.Initialize(index).has_value());
}

//////////////////////////////////////////////////////////////////////////
// Negative control: ReadNodes that takes it, and the first edit wrote into nothing.
TEST_F(CTerrainStreamTest, GroundThatNoEditCanGoByIsNotReadForOne)
{
	m_pSource = std::make_shared<CFieldSource>(pWhole);
	m_pSource->LoseFurthest();
	EXPECT_FALSE(m_stream.Initialize(m_pSource, 1'000u * MiB, true).has_value());
	EXPECT_TRUE(m_stream.Initialize(m_pSource, 1'000u * MiB, false).has_value());
}

//////////////////////////////////////////////////////////////////////////
// Negative control: MakeRoom that sees the field from before what has come, and counted what went with it for good.
TEST_F(CTerrainStreamTest, WhatComesAndGoesAtOnceTakesNoRoom)
{
	Open(1u);
	size_t const least{ m_stream.GetStats().numBytes };

	for (uint32_t i{ 0u }; i < 20u; ++i)
	{
		m_stream.WantFinest(m_user, std::array{ GetBoxAt(Math::Vec2{ -450.0f + 45.0f * static_cast<float>(i) }, 20.0f) });
		m_stream.Update();
		m_stream.Want(m_user, {});

		while (m_stream.GetStats().numBeingRead > 0u)
		{
			m_stream.Update();
		}
	}

	m_stream.Update();
	EXPECT_GT(m_stream.GetStats().numReadEver, 20u);
	EXPECT_EQ(m_stream.GetStats().numFamilies, 0u);
	EXPECT_EQ(m_stream.GetStats().numBytes, least);
}

//////////////////////////////////////////////////////////////////////////
// A ground that was all there, a dab, another that is taken back, a save, and that one made again: its tile came without those beside it, and the next save wrote the file's over it.
// Negative control: Take that marks no family of a ground that is all there.
TEST_F(CTerrainStreamTest, AnEditTakenBackBeforeASaveCanBeMadeAgainAfterIt)
{
	m_stream.Initialize(pWhole);
	m_user = m_stream.AddUser();
	STerrainData             data{ MakeHills() };
	std::vector<STile> const first{ Apply(data, SDab{ .centre = Math::IVec2{ -600 }, .radius = 20, .lift = 500 }) };
	std::vector<STile> const second{ Apply(data, SDab{ .centre = Math::IVec2{ 600, 590 }, .radius = 20, .lift = 300 }) };
	m_stream.Take(*pWhole->Edit(std::vector<STile>{ first }).value());

	std::shared_ptr<CHeightField const> const pFirst{ m_stream.GetField() };
	std::shared_ptr<CHeightField const> const pBoth{ pFirst->Edit(std::vector<STile>{ second }).value() };
	std::vector<uint32_t> const               changed{ pBoth->FindUnshared(*pFirst) };
	m_stream.Take(*pBoth);
	m_stream.Take(*pFirst);

	ASSERT_TRUE(m_stream.SetSource(std::make_shared<CFieldSource>(pFirst), *pFirst, 1u).has_value());
	Look(Math::Vec2{ 0.0f, -300.0f }, 5.0f);
	EXPECT_LT(m_stream.GetStats().numFamilies, 40u) << "of 85";

	// As a step of undo has it: the nodes alone.
	std::vector<SNodeAt> step;
	std::ranges::transform(changed, std::back_inserter(step), [&pBoth](uint32_t const node) { return pBoth->GetNodeAt(node); });
	m_stream.Take(*m_stream.GetField()->WithNodes(step));

	EXPECT_TRUE(IsCutWell(*m_stream.GetField()));
	EXPECT_TRUE(std::ranges::all_of(changed, [&](uint32_t const node) { return IsTheSame(m_stream.GetField()->GetNode(node), pBoth->GetNode(node)); }));
	EXPECT_EQ(m_stream.GetEdited(), changed);
}

//////////////////////////////////////////////////////////////////////////
// A tile of four times another's size meets it at a corner, far from where it is edited.
// Negative controls: HasGroundRound that does not ask for it, where Edit read samples that are not there; WantForEdit that does not either, where the edit was refused for good.
TEST_F(CTerrainStreamTest, AnEditGoesByATileOfAnyOtherSizeAtACorner)
{
	std::vector<STilePlace> places{ { .place = Math::IVec2{ 0 }, .level = 2u } };

	for (int32_t i{ 0 }; i < 2; ++i)
	{
		places.emplace_back(Math::IVec2{ -1, i }, 1u);
		places.emplace_back(Math::IVec2{ i, -1 }, 1u);
	}

	for (int32_t i{ 0 }; i < 4; ++i)
	{
		places.emplace_back(Math::IVec2{ -1 - i % 2, -1 - i / 2 }, 0u);
	}

	STerrainData const data{ MakeTerrain(GetHills, places) };
	auto const         pAll{ MakeField(data) };
	ASSERT_TRUE(m_stream.Initialize(std::make_shared<CFieldSource>(pAll), 1u, true).has_value());
	m_user = m_stream.AddUser();

	STerrainData             dabbed{ data };
	SDab const               dab{ .centre = Math::IVec2{ 480 }, .radius = 6, .lift = 400 };
	std::vector<STile> const tiles{ Apply(dabbed, dab) };
	ASSERT_EQ(tiles.size(), 1u);

	m_stream.WantFinest(m_user, std::array{ GetBoxAt(Math::Vec2{ dab.centre } * Spacing, 3.0f) });
	Wait();
	EXPECT_FALSE(m_stream.GetField()->Edit(std::vector<STile>{ tiles }).has_value());

	m_stream.WantForEdit(m_user, std::array{ GetBoxAt(Math::Vec2{ dab.centre } * Spacing, 3.0f) });
	Wait();
	auto const edited{ m_stream.GetField()->Edit(std::vector<STile>{ tiles }) };
	ASSERT_TRUE(edited.has_value()) << edited.error();

	// All that is there but the tile at the corner with those beside it.
	CHeightField index;
	ASSERT_TRUE(index.Initialize(pAll->GetIndex()).has_value());
	std::vector<SNodeAt> gone;

	for (uint32_t const child : pAll->GetNode(pAll->FindNode(1u, Math::IVec2{ -1 })).children)
	{
		gone.emplace_back(index.GetNodeAt(child));
	}

	EXPECT_FALSE(m_stream.GetField()->WithNodes(gone)->Edit(std::vector<STile>{ tiles }).has_value());

	auto const pWholeEdited{ pAll->Edit(std::vector<STile>{ tiles }).value() };
	EXPECT_TRUE(std::ranges::all_of(pWholeEdited->FindUnshared(*pAll), [&](uint32_t const node) { return IsTheSame((*edited)->GetNode(node), pWholeEdited->GetNode(node)); }));
}

//////////////////////////////////////////////////////////////////////////
// Negative control: StartReads that serves the first user whole.
TEST_F(CTerrainStreamTest, NoUserWaitsForAllThatAnotherWants)
{
	Open(1'000u * MiB);
	uint32_t const second{ m_stream.AddUser() };
	uint32_t const last{ pWhole->FindNode(1u, Math::IVec2{ TilesPerSide / 4 - 1 }) };

	m_stream.WantFinest(m_user, std::array{ GetBoxAt(Math::Vec2{ 0.0f }, 1'000.0f) });
	m_stream.Want(second, std::array{ last });
	Wait();

	std::vector<uint32_t> const reads{ m_pSource->GetReads() };
	EXPECT_LT(std::ranges::find(reads, last) - reads.begin(), std::ranges::ssize(reads) / 2);
}
} // namespace Tge::Terrain
