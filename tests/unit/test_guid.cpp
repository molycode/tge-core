#include <gtest/gtest.h>
#include <tge/derive_guid.hpp>
#include <tge/generate_guid.hpp>
#include <tge/guid.hpp>

#include <string>
#include <type_traits>
#include <unordered_set>

namespace
{
struct SOneTag;
struct SOtherTag;
using SOneGuid   = Tge::SGuid<SOneTag>;
using SOtherGuid = Tge::SGuid<SOtherTag>;

// One kind's GUID is not another's: neither is made from nor assigned to the other.
static_assert(!std::is_convertible_v<SOneGuid, SOtherGuid>);
static_assert(!std::is_assignable_v<SOneGuid&, SOtherGuid const&>);
} // namespace

//////////////////////////////////////////////////////////////////////////
// Negative control: write the low half's last group with {:011x}, and the text is a digit short.
TEST(Guid, IsWrittenAsFiveGroupsOfLowercaseHex)
{
	// A group that begins with a zero is written with it.
	SOneGuid const guid{ 0x0123456789AB4DEFull, 0x8FED0BA987654321ull };

	EXPECT_EQ(Tge::ToString(guid), "01234567-89ab-4def-8fed-0ba987654321");
}

//////////////////////////////////////////////////////////////////////////
// Negative control: have FromString fill the low half from the first sixteen digits, and the halves come back swapped.
TEST(Guid, IsReadBackFromItsOwnText)
{
	SOneGuid const guid{ 0x0123456789AB4DEFull, 0x8FEDCBA987654321ull };
	SOneGuid read{};

	ASSERT_TRUE(Tge::FromString(Tge::ToString(guid), read));
	EXPECT_EQ(read, guid);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: drop the test for '-', and the dash is no hex digit and the text is refused.
TEST(Guid, IsReadWithOrWithoutDashesAndInEitherCase)
{
	SOneGuid const guid{ 0x0123456789AB4DEFull, 0x8FEDCBA987654321ull };
	SOneGuid withDashes{};
	SOneGuid withoutDashes{};

	ASSERT_TRUE(Tge::FromString("01234567-89AB-4DEF-8FED-CBA987654321", withDashes));
	ASSERT_TRUE(Tge::FromString("0123456789ab4def8fedcba987654321", withoutDashes));
	EXPECT_EQ(withDashes, guid);
	EXPECT_EQ(withoutDashes, guid);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: accept any count of digits, and the short text is read and overwrites what was there.
TEST(Guid, TextThatIsNoGuidIsRefusedAndLeavesWhatWasThere)
{
	SOneGuid const before{ 1u, 2u };
	SOneGuid guid{ before };

	EXPECT_FALSE(Tge::FromString("", guid));
	EXPECT_FALSE(Tge::FromString("01234567-89ab-4def-8fed-cba98765432", guid));
	EXPECT_FALSE(Tge::FromString("01234567-89ab-4def-8fed-cba9876543210", guid));
	EXPECT_FALSE(Tge::FromString("0123456g-89ab-4def-8fed-cba987654321", guid));
	EXPECT_EQ(guid, before);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: have IsValid look at the high half alone, and a GUID with only low bits is none.
TEST(Guid, OnlyTheOneOfNoBitsIsNone)
{
	EXPECT_FALSE(Tge::IsValid(SOneGuid{}));
	EXPECT_TRUE(Tge::IsValid(SOneGuid{ 0u, 1u }));
	EXPECT_TRUE(Tge::IsValid(SOneGuid{ 1u, 0u }));
}

//////////////////////////////////////////////////////////////////////////
// Negative control: hash the high half alone, and the two GUIDs that differ in their low halves hash alike.
TEST(Guid, BothHalvesGoIntoItsHash)
{
	std::hash<SOneGuid> const hash{};

	EXPECT_NE(hash(SOneGuid{ 7u, 1u }), hash(SOneGuid{ 7u, 2u }));
	EXPECT_NE(hash(SOneGuid{ 1u, 7u }), hash(SOneGuid{ 2u, 7u }));
}

//////////////////////////////////////////////////////////////////////////
// Negative control: leave the version nibble as drawn, and it is 4 for one GUID in sixteen.
TEST(Guid, AGeneratedOneSaysItWasDrawn)
{
	for (int i{ 0 }; i < 64; ++i)
	{
		SOneGuid const guid{ Tge::GenerateGuid<SOneGuid>() };

		EXPECT_EQ((guid.high >> 12) & 0xFull, 0x4ull);
		EXPECT_EQ(guid.low >> 62, 0x2ull);
	}
}

//////////////////////////////////////////////////////////////////////////
// Negative control: return a fixed GUID from GenerateGuid, and the set holds one.
TEST(Guid, GeneratedOnesDiffer)
{
	std::unordered_set<SOneGuid> seen{};

	for (int i{ 0 }; i < 256; ++i)
	{
		seen.insert(Tge::GenerateGuid<SOneGuid>());
	}

	EXPECT_EQ(seen.size(), 256u);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: start both halves from one FNV offset, and the text is another.
// The value is the one tge-abm's crane.gltf.meta has kept since its models were converted.
TEST(Guid, ADerivedOneIsTheSameForTheSameNameForGood)
{
	EXPECT_EQ(Tge::ToString(Tge::DeriveGuid<SOneGuid>("crane/crane.gltf")), "4826b9e7-ba93-585f-a7a9-9753c5f3f7c6");
}

//////////////////////////////////////////////////////////////////////////
// Negative control: derive from the name's length alone, and the two names of one length give one GUID.
TEST(Guid, DerivedOnesOfTwoNamesDiffer)
{
	EXPECT_NE(Tge::DeriveGuid<SOneGuid>("yard/model/0"), Tge::DeriveGuid<SOneGuid>("yard/model/1"));
}

//////////////////////////////////////////////////////////////////////////
// Negative control: write version 4 into a derived GUID, and it says it was drawn.
TEST(Guid, ADerivedOneSaysItWasDerived)
{
	constexpr SOneGuid Guid{ Tge::DeriveGuid<SOneGuid>("yard/model/0") };

	EXPECT_EQ((Guid.high >> 12) & 0xFull, 0x5ull);
	EXPECT_EQ(Guid.low >> 62, 0x2ull);
}
