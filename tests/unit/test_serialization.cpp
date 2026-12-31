#include <gtest/gtest.h>
#include <tge/math/constants.hpp>
#include <tge/math/types.hpp>
#include <tge/reflection/are_equal.hpp>
#include <tge/reflection/describe_guid.hpp>
#include <tge/reflection/description.hpp>
#include <tge/reflection/find_fault.hpp>
#include <tge/logging/log.hpp>
#include <tge/serialization/issue_watch.hpp>
#include <tge/serialization/log_issues.hpp>
#include <tge/serialization/text.hpp>
#include <tge/testing/random_value.hpp>

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
struct SThingTag;

enum class EMood : uint8_t
{
	Calm,
	Wild
};

struct SSpan final
{
	float min{ 0.0f };
	float max{ 0.0f };
};

struct SWaves final
{
	float swell{ 0.25f };
	float reach{ 1.0f };
};

// Its kind says how the rest is meant.
struct SLamp final
{
	EMood mood{ EMood::Calm };
	float power{ 1.0f };
};

// Which mood follows which.
struct SMoodSwing final
{
	std::vector<EMood> moods{};
};

// Something of somebody else's.
struct SParcel final
{
	std::string               label{};
	Tge::Reflection::SRawValue held{};
};

// Nothing of it is saved.
struct SHidden final
{
	uint32_t numSeen{ 0u };
};

// A rule between values that say more of themselves than their number.
struct SRuled final
{
	float                    far{ 100.0f };
	std::vector<std::string> grounds{};
	float                    least{ 0.0f };
	float                    most{ 1.0f };
};

// One of each thing a field can be and say.
struct SThing final
{
	std::string                       path{};
	Tge::SGuid<SThingTag>             id{};
	EMood                             mood{ EMood::Calm };
	float                             weight{ 1.0f };
	float                             distance{ Tge::Math::Infinity };
	float                             near{ 1.0f };
	Tge::Math::Vec3                   position{ Tge::Math::Vec3Zero };
	Tge::Math::Quat                   rotation{ Tge::Math::IdentityQuat };
	SSpan                             span{ 1.0f, 1.0f };
	SWaves                            waves{};
	std::optional<SWaves>             other{};
	std::optional<std::string>        look{};
	std::vector<uint32_t>             removed{};
	std::vector<SThing>               parts{};
	std::vector<SWaves>               numbered{};
	std::vector<std::string>          names{};
	bool                              isBloomEnabled{ true };
	float                             bloom{ 0.0f };
	uint8_t                           channels{ 1u };
	int32_t                           order{ 0 };
	float                             gloss{ 0.0f };
	SHidden                           hidden{};
	SRuled                            ruled{};
	uint32_t                          seen{ 0u };
};

struct SGuarded final
{
	float mode{ 0.0f };
	float limit{ 1.0f };
};

struct SThings final
{
	std::vector<SThing> things{};
	float               scale{ 1.0f };
};
} // namespace

namespace Tge::Reflection
{
template <>
struct SDescription<EMood> final
{
	static constexpr std::string_view name{ "mood" };
	static constexpr std::array       names{ std::pair{ std::string_view{ "calm" }, EMood::Calm }, std::pair{ std::string_view{ "wild" }, EMood::Wild } };
};

template <>
struct SDescription<SSpan> final
{
	static constexpr std::string_view name{ "span" };
	static constexpr bool             isRow{ true };
	static constexpr bool             isOneTaken{ true };
	static constexpr std::tuple       fields{ SField{ "min", &SSpan::min }, SField{ "max", &SSpan::max } };

	static std::string_view GetFault(SSpan const& span) { return (span.min > span.max) ? "runs backwards" : ""; }
};

template <>
struct SDescription<SMoodSwing> final
{
	static constexpr std::string_view name{ "mood swing" };
	static constexpr std::tuple       fields{ SField{ "moods", &SMoodSwing::moods, { .isPlaceCounted = true } } };
};

template <>
struct SDescription<SParcel> final
{
	static constexpr std::string_view name{ "parcel" };
	static constexpr std::tuple       fields{ SField{ "label", &SParcel::label }, SField{ "held", &SParcel::held } };
};

template <>
struct SDescription<SLamp> final
{
	static constexpr std::string_view name{ "lamp" };
	static constexpr std::tuple       fields{
		SField{ "mood", &SLamp::mood, { .stated = EStated::Always } },
		SField{ "power", &SLamp::power },
	};
};

template <>
struct SDescription<SWaves> final
{
	static constexpr std::string_view name{ "waves" };
	static constexpr std::tuple       fields{
		SField{ "swell", &SWaves::swell, { .min = 0.0, .max = 1.0 } },
		SField{ "reach", &SWaves::reach, { .min = 0.0, .formerly = "fetch" } },
	};

	static std::string_view GetFault(SWaves const& waves) { return (waves.swell > waves.reach) ? "swells past its reach" : ""; }
};

template <>
struct SDescription<SHidden> final
{
	static constexpr std::string_view name{ "hidden" };
	static constexpr std::tuple       fields{ SField{ "numSeen", &SHidden::numSeen, { .isSaved = false } } };
};

template <>
struct SDescription<SRuled> final
{
	static constexpr std::string_view name{ "ruled" };
	static constexpr std::tuple       fields{
		SField{ "far", &SRuled::far, { .isInfiniteTaken = true } },
		SField{ "grounds", &SRuled::grounds, { .isPlaceCounted = true } },
		SField{ "least", &SRuled::least },
		SField{ "most", &SRuled::most },
	};

	static std::string_view GetFault(SRuled const& ruled) { return (ruled.least > ruled.most) ? "has its least over its most" : ""; }
};

template <>
struct SDescription<SThing> final
{
	static constexpr std::string_view name{ "thing" };
	static constexpr std::tuple       fields{
		SField{ "path", &SThing::path, { .stated = EStated::Required } },
		SField{ "id", &SThing::id },
		SField{ "mood", &SThing::mood },
		SField{ "weight", &SThing::weight, { .min = 0.0, .isMinOutside = true } },
		SField{ "distance", &SThing::distance, { .isInfiniteTaken = true } },
		SField{ "near", &SThing::near, { .isInfiniteTaken = true } },
		SField{ "position", &SThing::position },
		SField{ "rotation", &SThing::rotation },
		SField{ "span", &SThing::span, { .max = 1000.0 } },
		SField{ "waves", &SThing::waves },
		SField{ "other", &SThing::other },
		SField{ "look", &SThing::look, { .isFileName = true } },
		SField{ "removed", &SThing::removed },
		SField{ "parts", &SThing::parts },
		SField{ "numbered", &SThing::numbered, { .isPlaceCounted = true } },
		SField{ "names", &SThing::names, { .isFileName = true, .isPlaceCounted = true } },
		SField{ "bloom.enabled", &SThing::isBloomEnabled },
		SField{ "bloom.intensity", &SThing::bloom, { .formerly = "bloom" } },
		SField{ "channels", &SThing::channels },
		SField{ "order", &SThing::order },
		SField{ "gloss", &SThing::gloss, { .formerly = "sheen.gloss" } },
		SField{ "hidden", &SThing::hidden },
		SField{ "ruled", &SThing::ruled },
		SField{ "seen", &SThing::seen, { .isSaved = false } },
	};
};

template <>
struct SDescription<SGuarded> final
{
	static constexpr std::string_view name{ "guarded" };
	static constexpr std::tuple       fields{ SField{ "mode", &SGuarded::mode, { .stated = EStated::Required } }, SField{ "limit", &SGuarded::limit } };

	static std::string_view GetFault(SGuarded const& guarded) { return (guarded.mode > guarded.limit) ? "has a mode over its limit" : ""; }
};

template <>
struct SDescription<SThings> final
{
	static constexpr std::string_view name{ "things" };
	static constexpr std::tuple       fields{ SField{ "things", &SThings::things }, SField{ "scale", &SThings::scale } };
};
} // namespace Tge::Reflection

namespace
{
using namespace Tge;
using Reflection::AreEqual;
using Serialization::SFormat;
using Serialization::SIssue;
using Serialization::SUpgrade;

//////////////////////////////////////////////////////////////////////////
// Version 1 called the scale a size and counted it in halves.
void DoubleTheSize(Json::CDocument& document, Json::SNode& root, std::vector<SIssue>&)
{
	if (Json::SNode* const pSize{ FindChild(root, "size") }; pSize != nullptr)
	{
		float size{ 0.0f };

		ToNumber(*pSize, size);
		RemoveChild(root, *pSize);
		document.AddChild(root, "extent", document.MakeNumber(size * 2.0f));
	}
}

//////////////////////////////////////////////////////////////////////////
void RenameTheExtent(Json::CDocument& document, Json::SNode& root, std::vector<SIssue>&)
{
	if (Json::SNode* const pExtent{ FindChild(root, "extent") }; pExtent != nullptr)
	{
		RemoveChild(root, *pExtent);
		document.AddChild(root, "scale", *pExtent);
	}
}

constexpr std::array Upgrades{ SUpgrade{ 1u, &DoubleTheSize }, SUpgrade{ 2u, &RenameTheExtent } };
constexpr SFormat    ThingsFormat{ .noun = "things", .version = 3u, .upgrades = Upgrades };
constexpr SFormat    ThingFormat{ .noun = "thing", .layout = Json::FittedLayout, .advice = "begin anew" };

//////////////////////////////////////////////////////////////////////////
std::string Describe(std::vector<SIssue> const& issues)
{
	std::string text{};

	for (SIssue const& issue : issues)
	{
		text += std::format("{}{}: {}", text.empty() ? "" : "\n", issue.line, Serialization::Describe(issue));
	}

	return text;
}

//////////////////////////////////////////////////////////////////////////
// A thing of the path "p" and the keys, and what the reader says of it.
std::pair<SThing, std::string> ReadThing(std::string_view const keys)
{
	std::vector<SIssue> issues{};
	auto                read{ Serialization::ReadText<SThing>(std::format(R"({{ "version": 1, "path": "p", {} }})", keys), ThingFormat, issues) };

	return { read.has_value() ? std::move(*read) : SThing{ .path = read.error() }, Describe(issues) };
}

//////////////////////////////////////////////////////////////////////////
std::string WriteThing(SThing const& thing)
{
	std::vector<SIssue> issues{};
	std::string const   text{ Serialization::WriteText(thing, ThingFormat, issues) };

	return issues.empty() ? text : Describe(issues);
}

//////////////////////////////////////////////////////////////////////////
void ExpectDefaultWithIssue(std::string_view const keys, std::string_view const issue)
{
	auto const& [thing, issues]{ ReadThing(keys) };

	EXPECT_TRUE(AreEqual(thing, SThing{ .path = "p" })) << keys;
	EXPECT_EQ(issues, issue);
}
} // namespace

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, OnlyWhatIsNotItsDefaultIsWritten)
{
	SThing thing{ .path = "p", .span = { 1.0f, 2.0f }, .waves = { .reach = 3.0f }, .other = SWaves{}, .isBloomEnabled = false, .bloom = 0.5f, .seen = 4u };

	EXPECT_EQ(WriteThing(SThing{ .path = "p" }), "{\n\t\"version\": 1,\n\t\"path\": \"p\"\n}\n");
	EXPECT_EQ(WriteThing(thing), "{\n"
	                             "\t\"version\": 1,\n"
	                             "\t\"path\": \"p\",\n"
	                             "\t\"span\": [1, 2],\n"
	                             "\t\"waves\": { \"reach\": 3 },\n"
	                             "\t\"other\": {},\n"
	                             "\t\"bloom\": { \"enabled\": false, \"intensity\": 0.5 }\n"
	                             "}\n");
}

//////////////////////////////////////////////////////////////////////////
// The optional that is there says something else than one that is not.
TEST(Serialization, AnOptionalOfDefaultsReadsBackAsThere)
{
	EXPECT_TRUE(ReadThing(R"("other": {})").first.other.has_value());
	EXPECT_FALSE(ReadThing(R"("other": null)").first.other.has_value());
	EXPECT_EQ(ReadThing(R"("other": null)").second, "");
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, AValueThatCannotBeTakenLeavesTheDefaultWithAnIssue)
{
	ExpectDefaultWithIssue(R"("weight": "heavy")", "1: weight is no number; its default is taken");
	ExpectDefaultWithIssue(R"("weight": 0)", "1: weight is not over 0; its default is taken");
	ExpectDefaultWithIssue(R"("weight": 1e60)", "1: weight is a number past what a float holds; its default is taken");
	ExpectDefaultWithIssue(R"("position": [1, 2])", "1: position is no list of 3 numbers; its default is taken");
	ExpectDefaultWithIssue(R"("position": [1, 2, "3"])", "1: position is no list of 3 numbers; its default is taken");
	ExpectDefaultWithIssue(R"("mood": "angry")", "1: mood is no mood, which are 'calm', 'wild'; its default is taken");
	ExpectDefaultWithIssue(R"("mood": 1)", "1: mood is no mood, which are 'calm', 'wild'; its default is taken");
	ExpectDefaultWithIssue(R"("id": "none")", "1: id is no guid; its default is taken");
	ExpectDefaultWithIssue(R"("channels": 256)", "1: channels is no whole number from 0 to 255; its default is taken");
	ExpectDefaultWithIssue(R"("order": 1.5)", "1: order is no whole number from -2147483648 to 2147483647; its default is taken");
	ExpectDefaultWithIssue(R"("span": [1, 2, 3])", "1: span is no list of its 2 values: min, max; its default is taken");
	ExpectDefaultWithIssue(R"("span": [1, "2"])", "1: span has a 'max' that is no number; its default is taken");
	ExpectDefaultWithIssue(R"("span": [2, 1])", "1: span runs backwards; its default is taken");
	ExpectDefaultWithIssue(R"("span": [2, 2000])", "1: span has a value, max, that is over 1000; its default is taken");
	ExpectDefaultWithIssue(R"("span": "2")", "1: span is no number; its default is taken");
	ExpectDefaultWithIssue(R"("waves": 3)", "1: waves is no object; its default is taken");
	ExpectDefaultWithIssue(R"("other": [])", "1: other is no object; its default is taken");
	ExpectDefaultWithIssue(R"("look": "")", "1: look is empty; its default is taken");
	ExpectDefaultWithIssue(R"("removed": 3)", "1: removed is no list; its default is taken");
	ExpectDefaultWithIssue(R"("sheen": 3)", "1: sheen is no object; it is passed over");
	ExpectDefaultWithIssue(R"("waves": { "swell": 2 })", "1: waves.swell is over 1; its default is taken");
	ExpectDefaultWithIssue(R"("distance": -1e60)", "1: distance is a number past what a float holds; its default is taken");
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, WhatElseTheObjectSaysIsKept)
{
	auto const& [thing, issues]{ ReadThing(R"("weight": "heavy", "bloom": { "enabled": 3, "intensity": 0.5 }, "order": -4)") };

	EXPECT_EQ(thing.bloom, 0.5f);
	EXPECT_TRUE(thing.isBloomEnabled);
	EXPECT_EQ(thing.order, -4);
	EXPECT_EQ(issues, "1: weight is no number; its default is taken\n1: bloom.enabled is neither true nor false; its default is taken");
}

//////////////////////////////////////////////////////////////////////////
// Negative control: pass over an unknown key in silence, and a misspelt one looks like one left out on purpose.
TEST(Serialization, AnUnknownKeyIsPassedOverWithAnIssueThatNamesTheNearest)
{
	ExpectDefaultWithIssue(R"("wieght": 3)", "1: wieght is an unknown key, for 'weight' perhaps; it is passed over");
	ExpectDefaultWithIssue(R"("bloom": { "size": 3 })", "1: bloom.size is an unknown key; it is passed over");
	ExpectDefaultWithIssue(R"("seen": 3)", "1: seen is an unknown key; it is passed over");
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, AFormerNameIsReadAndTheNewOneWritten)
{
	auto const& [thing, issues]{ ReadThing(R"("waves": { "fetch": 7 })") };

	EXPECT_EQ(thing.waves.reach, 7.0f);
	EXPECT_EQ(issues, "");
	EXPECT_NE(WriteThing(thing).find("\"reach\": 7"), std::string::npos);

	auto const& [both, bothIssues]{ ReadThing(R"("waves": { "reach": 5, "fetch": 7 })") };

	EXPECT_EQ(both.waves.reach, 5.0f);
	EXPECT_EQ(bothIssues, "1: waves.fetch is what 'reach' was called, which is stated too; it is passed over");
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, OfAKeyStatedTwiceTheLastCounts)
{
	auto const& [thing, issues]{ ReadThing(R"("removed": [1, 2], "removed": [3])") };

	EXPECT_EQ(thing.removed, std::vector<uint32_t>{ 3u });
	EXPECT_EQ(issues, "1: removed is stated twice; the last one counts");

	// The first of a block's, too, and a value that would be none is not even looked at.
	auto const& [blocks, blockIssues]{ ReadThing(R"("bloom": { "enabled": false, "intensity": 2 }, "bloom": { "intensity": 3 }, "path": 5, "path": "q")") };

	EXPECT_EQ(blocks.path, "q");
	EXPECT_TRUE(blocks.isBloomEnabled);
	EXPECT_EQ(blocks.bloom, 3.0f);
	EXPECT_EQ(blockIssues, "1: bloom is stated twice; the last one counts\n1: path is stated twice; the last one counts\n1: path is stated twice; the last one counts");
}

//////////////////////////////////////////////////////////////////////////
// Negative control: look for a field before a block, and the block is a number that is none.
TEST(Serialization, AValueThatBecameABlockIsReadAsEither)
{
	EXPECT_EQ(ReadThing(R"("bloom": 0.5)").first.bloom, 0.5f);
	EXPECT_EQ(ReadThing(R"("bloom": 0.5)").second, "");
	EXPECT_EQ(ReadThing(R"("bloom": { "intensity": 0.5 })").first.bloom, 0.5f);
	EXPECT_EQ(ReadThing(R"("bloom": { "intensity": 0.5 })").second, "");

	// A value that left its block, which no other field is in.
	EXPECT_EQ(ReadThing(R"("sheen": { "gloss": 0.5 })").first.gloss, 0.5f);
	EXPECT_EQ(ReadThing(R"("sheen": { "gloss": 0.5 })").second, "");
}

//////////////////////////////////////////////////////////////////////////
// Read as the field, it would be written elsewhere at the next save, and two spellings of one key would be told apart by nobody.
TEST(Serialization, ABlocksFieldSpeltWithADotIsNoKey)
{
	ExpectDefaultWithIssue(R"("bloom.enabled": false)",
	                       "1: bloom.enabled is an unknown key, as what has a dot in its name stands in an object of its own; it is passed over");
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, TheFieldWhoseDefaultMendsItsTypesRuleIsTheOneNotTaken)
{
	auto const& [thing, issues]{ ReadThing(R"("waves": { "reach": 0.5, "swell": 0.75 })") };

	EXPECT_EQ(thing.waves.reach, 0.5f);
	EXPECT_EQ(thing.waves.swell, 0.25f);
	EXPECT_EQ(issues, "1: waves.swell swells past its reach; its default is taken");

	// The swell's default does not mend this one.
	auto const& [short_, shortIssues]{ ReadThing(R"("waves": { "swell": 0.75, "fetch": 0.125 })") };

	EXPECT_EQ(short_.waves.reach, 1.0f);
	EXPECT_EQ(short_.waves.swell, 0.75f);
	EXPECT_EQ(shortIssues, "1: waves.reach swells past its reach; its default is taken");
}

//////////////////////////////////////////////////////////////////////////
// Negative control: ask the rule after each field, and the reach is under the default swell before the swell is read.
TEST(Serialization, ARuleBrokenOnlyUntilTheNextFieldIsNotBroken)
{
	auto const& [thing, issues]{ ReadThing(R"("waves": { "reach": 0.125, "swell": 0.0625 })") };

	EXPECT_EQ(thing.waves.reach, 0.125f);
	EXPECT_EQ(thing.waves.swell, 0.0625f);
	EXPECT_EQ(issues, "");
}

//////////////////////////////////////////////////////////////////////////
// What was refused stays refused while the field at fault is looked for, and what was taken stays taken.
// Negative control: read each field again by its kind alone, and the grounds are two of three and `far` is 100.
TEST(Serialization, LookingForTheFieldAtFaultChangesNoOther)
{
	auto const& [thing, issues]{ ReadThing(R"("ruled": { "far": null, "grounds": ["sand", 5, "snow"], "least": 5, "most": 2 })") };

	EXPECT_EQ(thing.ruled.far, Math::Infinity);
	EXPECT_TRUE(thing.ruled.grounds.empty());
	EXPECT_EQ(thing.ruled.least, 0.0f);
	EXPECT_EQ(thing.ruled.most, 2.0f);
	EXPECT_EQ(issues, "1: ruled.grounds[1] is no text; it is left out\n"
	                  "1: ruled.grounds has an entry that cannot be read, and the others are known by their number; its default is taken\n"
	                  "1: ruled.least has its least over its most; its default is taken");
}

//////////////////////////////////////////////////////////////////////////
// A field its type requires is never guessed: without it the object is none.
TEST(Serialization, ARequiredFieldIsNotTheOneThatMendsARule)
{
	std::vector<SIssue> issues{};
	Json::CDocument     document{};
	SGuarded            guarded{};

	EXPECT_FALSE(Serialization::Read(**document.Parse(R"({ "mode": 5 })"), guarded, issues));
	EXPECT_EQ(Describe(issues), "1: has a mode over its limit");
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, APathIsNotTakenWhereAFilesNameIs)
{
	EXPECT_EQ(ReadThing(R"("look": "noon")").first.look, "noon");

	for (std::string_view const path : { "../noon", "a/b", "c:b", "..", "a\\\\b", "..\\u0000" })
	{
		ExpectDefaultWithIssue(std::format(R"("look": "{}")", path), "1: look is no file's name; its default is taken");
	}
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, AnEntryWithoutWhatItsTypeRequiresIsLeftOut)
{
	auto const& [thing, issues]{ ReadThing("\"parts\": [\n{ \"path\": \"a\" },\n{ \"order\": 1 },\n5,\n{ \"path\": 3 },\n{ \"path\": \"b\" }]") };

	ASSERT_EQ(thing.parts.size(), 2u);
	EXPECT_EQ(thing.parts[1].path, "b");
	EXPECT_EQ(issues, "3: parts[1] has no 'path'; it is left out\n"
	                  "4: parts[2] is no object; it is left out\n"
	                  "5: parts[3] has a 'path' that is no text; it is left out");
}

//////////////////////////////////////////////////////////////////////////
// Left out by itself, an entry would give those behind it another number.
TEST(Serialization, AListKnownByItsPlacesIsNoneWithoutOneOfItsEntries)
{
	EXPECT_EQ(ReadThing(R"("numbered": [{}, { "reach": 2 }])").first.numbered.size(), 2u);
	EXPECT_TRUE(ReadThing(R"("numbered": [{}, 5, { "reach": 2 }])").first.numbered.empty());
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, InfinityIsStatedAsNullWhereAFieldTakesIt)
{
	SThing thing{ .path = "p", .distance = 4.0f };

	EXPECT_EQ(ReadThing(R"("distance": 4)").first.distance, 4.0f);
	EXPECT_EQ(ReadThing(R"("distance": null)").first.distance, Math::Infinity);
	EXPECT_NE(WriteThing(thing).find("\"distance\": 4"), std::string::npos);

	std::vector<SIssue> issues{};
	EXPECT_NE(Serialization::WriteText(SThing{}, ThingFormat, issues, Serialization::EScope::Everything).find("\"distance\": null"), std::string::npos);
}

//////////////////////////////////////////////////////////////////////////
// A file's name on Linux is any bytes. Left out, it would take its object with it at the next load, though a guid beside it may still find the file.
// Negative control: write no text that is not UTF-8, and what is read has no path and is none.
TEST(Serialization, ATextThatIsNotUtf8IsWrittenWithWhatIsReadable)
{
	std::vector<SIssue> issues{};
	std::string const   text{ Serialization::WriteText(SThing{ .path = "caf\xE9.glb" }, ThingFormat, issues) };

	ASSERT_EQ(issues.size(), 1u);
	EXPECT_EQ(Serialization::Describe(issues[0]), "path is not UTF-8; what is not is written as a replacement character");
	EXPECT_EQ(Serialization::ReadText<SThing>(text, ThingFormat, issues)->path, "caf\xEF\xBF\xBD.glb");
}

//////////////////////////////////////////////////////////////////////////
// Negative control: nothing said of a field that is always written and is not there, and a light nobody gave a kind is one of the default's in silence.
TEST(Serialization, AFieldThatIsAlwaysWrittenIsMissedWhereItIsNotThere)
{
	std::vector<SIssue> issues{};

	EXPECT_EQ(Serialization::WriteText(SLamp{}, ThingFormat, issues), "{\n\t\"version\": 1,\n\t\"mood\": \"calm\"\n}\n");
	ASSERT_TRUE(issues.empty());

	EXPECT_EQ(Serialization::ReadText<SLamp>(R"({ "version": 1, "power": 2 })", ThingFormat, issues)->power, 2.0f);
	ASSERT_EQ(issues.size(), 1u);
	EXPECT_EQ(Serialization::Describe(issues[0]), "mood is not stated; its default is taken");
}

//////////////////////////////////////////////////////////////////////////
// Of the digits as they were, whatever the layout of the file it goes back into. Equality is of what it says, not of how it was set.
// Negative control: keep the keys in the order of the file, and the parcel read back from the other layout is another.
TEST(Serialization, AValueThatNobodyKnowsIsKeptAsItIs)
{
	constexpr SFormat   SplitFormat{ .noun = "parcel" };
	constexpr SFormat   LineFormat{ .noun = "parcel", .layout = Json::FittedLayout };
	std::vector<SIssue> issues{};
	auto const          read{ Serialization::ReadText<SParcel>(R"({ "version": 1, "label": "a", "held": { "to": [1.50, null, { "x": 1e3 }], "b": "\u00e9" } })", LineFormat, issues) };

	ASSERT_TRUE(read.has_value()) << read.error();
	EXPECT_EQ(read->held.text, "{ \"b\": \"\xC3\xA9\", \"to\": [ 1.50, null, { \"x\": 1e3 } ] }");

	for (SFormat const& format : { SplitFormat, LineFormat })
	{
		EXPECT_TRUE(Reflection::AreEqual(*Serialization::ReadText<SParcel>(Serialization::WriteText(*read, format, issues), format, issues), *read));
	}

	EXPECT_TRUE(issues.empty()) << Describe(issues);
	EXPECT_EQ(Serialization::WriteText(SParcel{ "a", { "{ torn" } }, LineFormat, issues), "{\n\t\"version\": 1,\n\t\"label\": \"a\"\n}\n");
	EXPECT_EQ(Describe(issues), "0: held is no JSON; it is left out");
}

//////////////////////////////////////////////////////////////////////////
// A tool that writes what it read over its file has to know which of the two it is.
// Negative control: count a slip of a known key among the keys that nobody reads, and "powr" is thrown away.
TEST(Serialization, AWatchKnowsWhetherAFileWouldLoseSomething)
{
	static constexpr SFormat LampFormat{ .noun = "lamp" };
	Logging::CLog const log{ "SerializationTests" };

	auto const hasLoss{ [&log](std::string_view const text)
	{
		std::vector<SIssue>        issues{};
		Serialization::CIssueWatch watch{};

		watch.Initialize();
		static_cast<void>(Serialization::ReadText<SLamp>(text, LampFormat, issues));
		Serialization::LogIssues(log, "lamp", issues);
		watch.Terminate();
		EXPECT_EQ(watch.GetIssues().size(), 1u) << text;

		return watch.HasLoss();
	} };

	EXPECT_FALSE(hasLoss(R"({ "version": 1, "mood": "calm", "power": 3, "somethingFromLongAgo": 1 })"));
	EXPECT_FALSE(hasLoss(R"({ "version": 1, "mood": "calm", "power": 3, "power": 4 })"));
	EXPECT_TRUE(hasLoss(R"({ "version": 1, "mood": "calm", "powr": 3 })"));
	EXPECT_TRUE(hasLoss(R"({ "version": 1, "mood": "calm", "power": "3" })"));
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, WhatNoFileCanHoldIsLeftOutWithAnIssue)
{
	EXPECT_EQ(WriteThing(SThing{ .path = "p", .weight = std::numeric_limits<float>::quiet_NaN() }), "0: weight is not finite, which a file cannot hold; it is left out");
	EXPECT_EQ(WriteThing(SThing{ .path = "p", .mood = static_cast<EMood>(9) }), "0: mood is 9, which is no mood; it is left out");
	EXPECT_EQ(WriteThing(SThing{ .path = "p", .near = -Math::Infinity }), "0: near is not finite, which a file cannot hold; it is left out");

	std::vector<SIssue> ofSwing{};
	Serialization::WriteText(SMoodSwing{ { EMood::Wild, static_cast<EMood>(9), EMood::Calm } }, ThingFormat, ofSwing);
	EXPECT_EQ(Describe(ofSwing), "0: moods[1] is 9, which is no mood; it is left out\n"
	                             "0: moods has an entry that a file cannot hold, and the others are known by their number; it is left out");

	// As many levels as a file is read with, and one that nobody would read.
	SThing nested{ .path = "p" };

	for (uint32_t level{ 0u }; level < 40u; ++level)
	{
		nested = SThing{ .path = "p", .parts = { nested } };
	}

	std::vector<SIssue> issues{};
	std::string const   text{ Serialization::WriteText(nested, ThingFormat, issues) };

	ASSERT_EQ(issues.size(), 1u);
	EXPECT_EQ(issues[0].message, "is nested deeper than a file is read; it is left out");
	issues.clear();
	EXPECT_TRUE(Serialization::ReadText<SThing>(text, ThingFormat, issues).has_value());
	EXPECT_TRUE(issues.empty());
}

//////////////////////////////////////////////////////////////////////////
// Written, each would be a line that a reader warns of or that says nothing.
TEST(Serialization, WhatSaysNothingIsNotWritten)
{
	EXPECT_EQ(WriteThing(SThing{ .path = "p", .look = "", .hidden = { 3u } }), WriteThing(SThing{ .path = "p" }));
}

//////////////////////////////////////////////////////////////////////////
// Negative control: read each level again for every field that may be at fault, and twenty levels take seconds.
TEST(Serialization, ManyLevelsWithAFaultAreReadOnce)
{
	std::string text{ R"({ "path": "p", "waves": { "swell": 0.75, "reach": 0.5 } })" };

	for (uint32_t level{ 0u }; level < 30u; ++level)
	{
		text = std::format(R"({{ "path": "p", "waves": {{ "swell": 0.75, "reach": 0.5 }}, "parts": [{}] }})", text);
	}

	std::vector<SIssue> issues{};
	Json::CDocument     document{};
	SThing              thing{};

	EXPECT_TRUE(Serialization::Read(**document.Parse(text), thing, issues));
	EXPECT_EQ(issues.size(), 31u);
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, AFileThatIsWrongThroughoutSaysSoInAFewIssues)
{
	std::string text{ "[" };

	for (uint32_t entry{ 0u }; entry < 5'000u; ++entry)
	{
		text += "[],";
	}

	std::vector<SIssue>   issues{};
	std::vector<uint32_t> numbers{};
	Json::CDocument       document{};

	EXPECT_TRUE(Serialization::Read(**document.Parse(text + "3]"), numbers, issues));
	EXPECT_EQ(numbers, std::vector<uint32_t>{ 3u });
	EXPECT_EQ(issues.size(), 1'001u);
	EXPECT_EQ(issues.back().message, "there is more here and behind it that could not be taken as it stands");
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, AnOlderTextIsReadByEachStepFromItsVersionOn)
{
	std::vector<SIssue> issues{};

	EXPECT_EQ(Serialization::ReadText<SThings>(R"({ "version": 1, "size": 3 })", ThingsFormat, issues)->scale, 6.0f);
	EXPECT_EQ(Serialization::ReadText<SThings>(R"({ "version": 2, "extent": 3 })", ThingsFormat, issues)->scale, 3.0f);
	EXPECT_EQ(Serialization::ReadText<SThings>(R"({ "version": 3, "scale": 3 })", ThingsFormat, issues)->scale, 3.0f);
	EXPECT_TRUE(issues.empty()) << Describe(issues);
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, ATextOfNoVersionThatIsReadIsRefusedWithTheReason)
{
	std::vector<SIssue> issues{};
	auto const          getError = [&issues](std::string_view const text, SFormat const& format)
	{ return Serialization::ReadText<SThings>(text, format, issues).error_or("read"); };

	EXPECT_EQ(getError(R"({ "version": 4 })", ThingsFormat), "is of things version 4 where 1 to 3 are read");
	EXPECT_EQ(getError(R"({ "version": 0 })", ThingFormat), "is of thing version 0 where 1 is read; begin anew");
	EXPECT_EQ(getError(R"({ "version": "1" })", ThingFormat), "states no thing version where 1 is read");
	// Without a step from version 2, none older than 3 can be read.
	constexpr std::array Gap{ Upgrades[0] };
	EXPECT_EQ(getError(R"({ "version": 1 })", SFormat{ .noun = "things", .version = 3u, .upgrades = Gap }), "is of things version 1 where 3 is read");
	EXPECT_EQ(getError("{}", ThingFormat), "states no thing version where 1 is read");
	EXPECT_EQ(getError("[]", ThingFormat), "is no JSON object");
	EXPECT_EQ(getError("{\n\"version\" 1 }", ThingFormat), "is no JSON: line 2, column 11: expected ':'");
	EXPECT_TRUE(issues.empty());
}

//////////////////////////////////////////////////////////////////////////
TEST(Serialization, ATextWhoseRootLacksWhatItsTypeRequiresIsRefused)
{
	std::vector<SIssue> issues{};
	auto const          read{ Serialization::ReadText<SThing>(R"({ "version": 1, "order": 3 })", ThingFormat, issues) };

	ASSERT_FALSE(read.has_value());
	EXPECT_EQ(read.error(), "has no 'path'");
	EXPECT_TRUE(issues.empty());
}

//////////////////////////////////////////////////////////////////////////
// Negative control: write a float by six digits, and the numbers differ.
TEST(Serialization, RandomValuesReadBackAsTheyWereAndAsTheSameText)
{
	Testing::TRandom random{ 3u };
	size_t           numCharacters{ 0u };

	for (uint32_t trial{ 0u }; trial < 1'000u; ++trial)
	{
		SThings const       written{ Testing::MakeRandom<SThings>(random) };
		std::vector<SIssue> issues{};
		std::string const   text{ Serialization::WriteText(written, ThingsFormat, issues) };
		auto const          read{ Serialization::ReadText<SThings>(text, ThingsFormat, issues) };

		ASSERT_TRUE(issues.empty()) << Describe(issues) << text;
		ASSERT_TRUE(AreEqual(*read, written)) << text;
		ASSERT_EQ(Serialization::WriteText(*read, ThingsFormat, issues), text);
		numCharacters += text.size();
	}

	EXPECT_GT(numCharacters, 50'000u);
}

//////////////////////////////////////////////////////////////////////////
// Texts altered at random: whatever is read keeps to every rule of its type.
TEST(Serialization, ADamagedTextIsReadToAValueThatIsValid)
{
	Testing::TRandom    random{ 5u };
	std::vector<SIssue> issues{};
	SThings             whole{};
	size_t              numRead{ 0u };
	auto const          takeBelow = [&random](size_t const end) { return static_cast<size_t>(random() % end); };

	whole.things.emplace_back(SThing{ .path = "a", .weight = 2.0f, .position = { 1.0f, 2.0f, 3.0f }, .span = { 1.0f, 2.0f }, .waves = { 0.5f, 2.0f }, .removed = { 1u, 2u } });
	whole.things.back().parts.emplace_back(SThing{ .path = "b", .mood = EMood::Wild, .other = SWaves{ 0.125f, 0.5f }, .bloom = 0.5f });

	std::string const text{ Serialization::WriteText(whole, ThingsFormat, issues) };

	for (uint32_t trial{ 0u }; trial < 20'000u; ++trial)
	{
		std::string damaged{ text };

		for (size_t edit{ takeBelow(3u) }; edit <= 2u; ++edit)
		{
			damaged[takeBelow(damaged.size())] = text[takeBelow(text.size())];
		}

		issues.clear();

		if (auto const read{ Serialization::ReadText<SThings>(damaged, ThingsFormat, issues) }; read.has_value())
		{
			++numRead;
			ASSERT_TRUE(Reflection::IsValid(*read)) << damaged;
		}
	}

	EXPECT_GT(numRead, 1'000u);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: leave the key out of the comparison, and the second kind is counted as the first.
TEST(Serialization, IssuesOfAKindAreOneLine)
{
	std::vector<SIssue> issues{};

	for (uint32_t light{ 0u }; light < 40u; ++light)
	{
		issues.emplace_back(light + 1u, std::format("lights[{}].cone", light), "is an unknown key");
		issues.emplace_back(light + 1u, std::format("lights[{}].size", light), "is an unknown key");
	}

	for (uint32_t light{ 0u }; light < 40u; ++light)
	{
		issues.emplace_back(9u, std::format("lights[{}]", light), "has no 'type'");
	}

	issues.emplace_back(0u, "", "has a\nb");

	// The last has no line of its own to write into a log.
	EXPECT_EQ(Serialization::Summarize("a.layer", issues),
	          (std::vector<std::string>{ "a.layer:1: lights[0].cone is an unknown key (and 39 more like it)",
	                                     "a.layer:1: lights[0].size is an unknown key (and 39 more like it)",
	                                     "a.layer:9: lights[0] has no 'type' (and 39 more like it)", "a.layer: has a?b" }));

	issues.clear();

	for (uint32_t key{ 0u }; key < 20u; ++key)
	{
		issues.emplace_back(1u, std::format("key{}", key), "is an unknown key");
	}

	EXPECT_EQ(Serialization::Summarize("a.layer", issues).size(), 17u);
	EXPECT_EQ(Serialization::Summarize("a.layer", issues).back(), "a.layer: and 4 more that could not be taken as they stand");
}
