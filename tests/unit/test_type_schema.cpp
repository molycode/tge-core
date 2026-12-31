#include <tge/guid.hpp>
#include <tge/json/document.hpp>
#include <tge/json/layout.hpp>
#include <tge/math/constants.hpp>
#include <tge/math/types.hpp>
#include <tge/reflection/are_equal.hpp>
#include <tge/reflection/describe_guid.hpp>
#include <tge/reflection/find_fault.hpp>
#include <tge/reflection/get_type_info.hpp>
#include <tge/reflection/value.hpp>
#include <tge/serialization/describe_type.hpp>
#include <tge/serialization/made_type.hpp>
#include <tge/serialization/read.hpp>
#include <tge/serialization/text.hpp>
#include <tge/serialization/write.hpp>
#include <tge/testing/random_value.hpp>

#include <gtest/gtest.h>
#include <array>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace Tge::Testing
{
namespace
{
enum class EPull : uint8_t
{
	Down = 3,
	Up   = 7
};

struct SCable final
{
	float    length{ 1.5f };
	uint32_t numStrands{ 7u };
};

// One field of every kind that a schema can say how to make, and one of each that it cannot.
struct SLever final
{
	bool                   isStuck{ false };
	uint8_t                channel{ 3u };
	int32_t                offset{ -4 };
	uint32_t               numPulls{ 1u };
	float                  force{ 12.5f };
	Math::Vec2             size{ 0.5f };
	Math::Vec3             color{ 1.0f, 0.5f, 0.25f };
	Math::Vec4             tint{ 1.0f };
	Math::Quat             turn{ Math::IdentityQuat };
	std::string            sound{ "clack" };
	SGuid<struct SDoorTag> door{};
	EPull                  pull{ EPull::Up };
	SCable                 cable{};
	std::vector<float>     stops{ 0.25f, 0.5f };
	std::optional<float>   delay{};
	float                  reach{ std::numeric_limits<float>::infinity() };
};
} // namespace
} // namespace Tge::Testing

template <>
struct Tge::Reflection::SDescription<Tge::Testing::EPull> final
{
	static constexpr std::string_view name{ "pull" };
	static constexpr std::array       names{
		std::pair{ std::string_view{ "down" }, Tge::Testing::EPull::Down },
		std::pair{ std::string_view{ "up" }, Tge::Testing::EPull::Up },
	};
};

template <>
struct Tge::Reflection::SDescription<Tge::Testing::SCable> final
{
	static constexpr std::string_view name{ "cable" };
	static constexpr std::tuple       fields{
		SField{ "length", &Tge::Testing::SCable::length, { .unit = "m", .min = 0.0, .isMinOutside = true } },
		SField{ "numStrands", &Tge::Testing::SCable::numStrands },
	};
};

template <>
struct Tge::Reflection::SDescription<Tge::Testing::SLever> final
{
	static constexpr std::string_view name{ "lever" };
	static constexpr std::tuple       fields{
		SField{ "isStuck", &Tge::Testing::SLever::isStuck },
		SField{ "channel", &Tge::Testing::SLever::channel, { .max = 7.0 } },
		SField{ "offset", &Tge::Testing::SLever::offset },
		SField{ "numPulls", &Tge::Testing::SLever::numPulls, { .stated = EStated::Always } },
		SField{ "motion.force", &Tge::Testing::SLever::force, { .unit = "N", .min = 0.0, .max = 0.1e4, .formerly = "force" } },
		SField{ "motion.size", &Tge::Testing::SLever::size },
		SField{ "color", &Tge::Testing::SLever::color, { .isColor = true } },
		SField{ "tint", &Tge::Testing::SLever::tint },
		SField{ "turn", &Tge::Testing::SLever::turn },
		SField{ "sound", &Tge::Testing::SLever::sound, { .isFileName = true, .asset = "sound", .note = "heard at each pull" } },
		SField{ "door", &Tge::Testing::SLever::door },
		SField{ "pull", &Tge::Testing::SLever::pull },
		SField{ "cable", &Tge::Testing::SLever::cable },
		SField{ "stops", &Tge::Testing::SLever::stops },
		SField{ "delay", &Tge::Testing::SLever::delay },
		SField{ "reach", &Tge::Testing::SLever::reach, { .min = 0.0, .isInfiniteTaken = true } },
	};
};

namespace Tge::Testing
{
namespace
{
constexpr Serialization::SFormat SchemaFormat{ .noun = "type", .layout = Json::FittedLayout };

//////////////////////////////////////////////////////////////////////////
// The lever as a program knows it that has only its file.
void MakeLever(Serialization::CMadeType& outMade)
{
	std::vector<Serialization::SIssue> issues{};
	std::string const                  text{ Serialization::WriteText(Serialization::DescribeType(Reflection::GetTypeInfo<SLever>()), SchemaFormat, issues) };

	outMade.Initialize(Serialization::ReadText<Serialization::STypeSchema>(text, SchemaFormat, issues).value_or(Serialization::STypeSchema{}), issues);
	EXPECT_TRUE(issues.empty()) << issues.front().path << ' ' << issues.front().message;
}

//////////////////////////////////////////////////////////////////////////
std::string Write(Reflection::STypeInfo const& type, void const* const pValue, Serialization::EScope const scope = Serialization::EScope::Changes)
{
	Json::CDocument                    document{};
	std::vector<Serialization::SIssue> issues{};

	return Serialization::CloseText(document, Serialization::WriteValue(document, type, pValue, scope, issues), SchemaFormat);
}

//////////////////////////////////////////////////////////////////////////
std::vector<Serialization::SIssue> Read(std::string const& text, Reflection::STypeInfo const& type, void* const pValue)
{
	Json::CDocument                                document{};
	std::vector<Serialization::SIssue>             issues{};
	std::expected<Json::SNode*, std::string> const root{ Serialization::OpenText(document, text, SchemaFormat, issues) };

	EXPECT_TRUE(root.has_value()) << root.error();
	Serialization::ReadValue(**root, type, pValue, issues);

	return issues;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// Negative control: leave the schema's defaults unread, and a lever that says nothing of its force has none.
TEST(TypeSchema, AMadeTypeReadsAndWritesWhatTheTypeItselfDoes)
{
	Serialization::CMadeType made{};
	MakeLever(made);

	TRandom random{ 20261231u };

	for (uint32_t round{ 0u }; round < 500u; ++round)
	{
		SLever const       lever{ MakeRandom<SLever>(random) };
		std::string const  text{ Write(Reflection::GetTypeInfo<SLever>(), &lever) };
		Reflection::CValue value{ made.GetInfo() };

		EXPECT_TRUE(Read(text, made.GetInfo(), value.Get()).empty()) << text;
		ASSERT_EQ(Write(made.GetInfo(), value.Get()), text);
	}
}

//////////////////////////////////////////////////////////////////////////
// Those among them that it holds as they are in the file.
// Negative control: leave the schema's defaults unread, and the made value is all zeros.
TEST(TypeSchema, AMadeValueBeginsWithTheDefaultsOfTheType)
{
	Serialization::CMadeType made{};
	MakeLever(made);

	SLever const lever{};

	EXPECT_EQ(Write(made.GetInfo(), Reflection::CValue{ made.GetInfo() }.Get(), Serialization::EScope::Everything),
	          Write(Reflection::GetTypeInfo<SLever>(), &lever, Serialization::EScope::Everything));
}

//////////////////////////////////////////////////////////////////////////
TEST(TypeSchema, AMadeValueIsCopiedAndComparedByWhatItHolds)
{
	Serialization::CMadeType made{};
	MakeLever(made);

	Reflection::CValue changed{ made.GetInfo() };
	EXPECT_TRUE(Read(R"({ "version": 1, "numPulls": 1, "cable": { "length": 2 } })", made.GetInfo(), changed.Get()).empty());

	Reflection::CValue const copy{ changed };
	EXPECT_TRUE(Reflection::AreEqual(made.GetInfo(), copy.Get(), changed.Get()));
	EXPECT_FALSE(Reflection::AreEqual(made.GetInfo(), copy.Get(), GetDefault(made.GetInfo())));

	changed.Set(GetDefault(made.GetInfo()));
	EXPECT_EQ(Write(made.GetInfo(), copy.Get()), "{\n\t\"version\": 1,\n\t\"numPulls\": 1,\n\t\"cable\": { \"length\": 2 }\n}\n");
}

//////////////////////////////////////////////////////////////////////////
// Limits, former names and whether a field has to be stated are the type's in a tool too.
TEST(TypeSchema, AMadeTypeHoldsItsValuesToTheRulesOfTheirFields)
{
	Serialization::CMadeType made{};
	MakeLever(made);

	std::string const text{ R"({ "version": 1, "channel": 8, "force": 3, "cable": { "length": 0 }, "pull": "sideways", "arm": 2 })" };
	SLever            lever{};
	Reflection::CValue value{ made.GetInfo() };

	std::vector<Serialization::SIssue> const issues{ Read(text, Reflection::GetTypeInfo<SLever>(), &lever) };
	std::vector<Serialization::SIssue> const issuesOfMade{ Read(text, made.GetInfo(), value.Get()) };

	ASSERT_EQ(issues.size(), 5u);
	ASSERT_EQ(issuesOfMade.size(), issues.size());

	for (size_t index{ 0u }; index < issues.size(); ++index)
	{
		EXPECT_EQ(issuesOfMade[index].path, issues[index].path);
		EXPECT_EQ(issuesOfMade[index].message, issues[index].message);
	}

	EXPECT_EQ(Write(made.GetInfo(), value.Get()), Write(Reflection::GetTypeInfo<SLever>(), &lever));
}

//////////////////////////////////////////////////////////////////////////
// What the compiler refuses of a compiled type: an object under a key that is a number too would end the program at the first write.
// Negative control: take every name, and the lever with a force of its own and one in a block is written into a number.
TEST(TypeSchema, AFieldThatNoFileCouldHoldBesideTheOthersIsLeftOut)
{
	Serialization::STypeSchema schema{ .name = "lever" };

	for (std::string_view const name : { "force", "force.most", "", ".", "arm..length", "arm.length", "arm", "force" })
	{
		schema.fields.emplace_back(Serialization::SFieldSchema{ .name = std::string{ name }, .kind = Reflection::EKind::Float });
	}

	schema.fields.emplace_back(Serialization::SFieldSchema{ .name = "a.b.c.d.e.f.g.h.i.j", .kind = Reflection::EKind::Float });
	schema.fields.emplace_back(Serialization::SFieldSchema{ .name = "weight", .kind = Reflection::EKind::Float, .formerly = "force" });

	std::vector<Serialization::SIssue> issues{};
	Serialization::CMadeType           made{};
	made.Initialize(schema, issues);

	ASSERT_EQ(made.GetInfo().fields.size(), 2u);
	EXPECT_EQ(made.GetInfo().fields[0].name, "force");
	EXPECT_EQ(made.GetInfo().fields[1].name, "arm.length");
	EXPECT_EQ(issues.size(), 8u);
}

//////////////////////////////////////////////////////////////////////////
TEST(TypeSchema, ADefaultThatIsNoValueOfItsFieldIsToldOf)
{
	std::vector<Serialization::SIssue> issues{};
	Serialization::CMadeType           made{};

	made.Initialize(Serialization::STypeSchema{ .name = "lever", .fields = { { .name = "force", .kind = Reflection::EKind::Float, .defaultValue = { "\"much\"" } },
	                                                                         { .name = "reach", .kind = Reflection::EKind::Float, .min = 1.0f, .defaultValue = { "0" } } } }, issues);

	ASSERT_EQ(issues.size(), 2u);
	EXPECT_EQ(issues[0].path, "lever.force");
	EXPECT_EQ(issues[1].path, "lever.reach");
}

//////////////////////////////////////////////////////////////////////////
// A game built on a later core than the tool. Negative control: require the kind, and the field is none of the type and its value is lost.
TEST(TypeSchema, AFieldOfAKindThatIsNotKnownIsKeptAsItIs)
{
	std::vector<Serialization::SIssue> issues{};
	Serialization::CMadeType           made{};

	made.Initialize(*Serialization::ReadText<Serialization::STypeSchema>(
	                    R"({ "version": 1, "name": "door", "fields": [ { "name": "pose", "kind": "dualQuaternion", "default": [ 0, 1 ] } ] })", SchemaFormat, issues), issues);

	EXPECT_EQ(issues.size(), 1u);

	Reflection::CValue value{ made.GetInfo() };
	std::string const  text{ "{\n\t\"version\": 1,\n\t\"pose\": [0.50, 1]\n}\n" };

	EXPECT_EQ(Write(made.GetInfo(), value.Get()), "{\n\t\"version\": 1\n}\n");
	EXPECT_TRUE(Read(text, made.GetInfo(), value.Get()).empty());
	EXPECT_EQ(Write(made.GetInfo(), value.Get()), text);
}
} // namespace Tge::Testing
