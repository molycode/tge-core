#include <gtest/gtest.h>
#include <tge/math/constants.hpp>
#include <tge/math/types.hpp>
#include <tge/reflection/are_equal.hpp>
#include <tge/reflection/assign.hpp>
#include <tge/reflection/description.hpp>
#include <tge/reflection/find_fault.hpp>
#include <tge/reflection/find_field.hpp>
#include <tge/reflection/get_type_info.hpp>
#include <tge/reflection/overrides.hpp>

#include <array>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
enum class EShape : uint8_t
{
	Box,
	Ball
};

struct SKey final
{
	float at{ 1.0f };
	float value{ 1.0f };
};

struct SFog final
{
	bool                enabled{ false };
	float               extinction{ 0.02f };
	Tge::Math::Vec3     albedo{ 0.9f };
	std::optional<bool> isLit{};
};

struct SPlace final
{
	SFog                     fog{};
	EShape                   shape{ EShape::Ball };
	std::string              name{};
	std::vector<SKey>        keys{};
	std::optional<SFog>      other{};
	std::vector<SPlace>      inside{};
	uint32_t                 count{ 3u };
};

struct SFogOverride final
{
	uint32_t             index{ 0u };
	std::optional<bool>  enabled{};
	std::optional<float> extinction{};
	std::optional<bool>  isLit{};
};

// Descriptions the compiler is to refuse.
struct SForgotten final
{
	float one{ 0.0f };
	float two{ 0.0f };
};

struct STwice final
{
	float one{ 0.0f };
	float two{ 0.0f };
};

struct SFormer final
{
	float one{ 0.0f };
	float two{ 0.0f };
};

struct SBlockAndValue final
{
	float one{ 0.0f };
	float two{ 0.0f };
};
} // namespace

namespace Tge::Reflection
{
template <>
struct SDescription<EShape> final
{
	static constexpr std::string_view name{ "shape" };
	static constexpr std::array       names{ std::pair{ std::string_view{ "box" }, EShape::Box }, std::pair{ std::string_view{ "ball" }, EShape::Ball } };
};

template <>
struct SDescription<SKey> final
{
	static constexpr std::string_view name{ "key" };
	static constexpr bool             isRow{ true };
	static constexpr std::tuple       fields{ SField{ "at", &SKey::at, { .min = 0.7 } }, SField{ "value", &SKey::value } };
};

template <>
struct SDescription<SFog> final
{
	static constexpr std::string_view name{ "fog" };
	static constexpr std::tuple       fields{
		SField{ "enabled", &SFog::enabled },
		SField{ "extinction", &SFog::extinction, { .unit = "/m", .min = 0.0, .formerly = "density" } },
		SField{ "albedo", &SFog::albedo, { .min = 0.0, .max = 1.0 } },
		SField{ "isLit", &SFog::isLit },
	};

	static std::string_view GetFault(SFog const& fog) { return (fog.enabled && (fog.extinction == 0.0f)) ? "is enabled and none" : ""; }
};

template <>
struct SDescription<SPlace> final
{
	static constexpr std::string_view name{ "place" };
	static constexpr std::tuple       fields{
		SInlined{ &SPlace::fog },
		SField{ "shape", &SPlace::shape },
		SField{ "name", &SPlace::name },
		SField{ "keys", &SPlace::keys, { .min = 0.0 } },
		SField{ "other", &SPlace::other },
		SField{ "inside", &SPlace::inside },
		SField{ "count", &SPlace::count, { .min = 1.0, .max = 8.0, .isMaxOutside = true } },
	};
};

template <>
struct SDescription<SFogOverride> final
{
	static constexpr std::string_view name{ "fog override" };
	static constexpr std::tuple       fields{
		SField{ "index", &SFogOverride::index },
		SField{ "enabled", &SFogOverride::enabled },
		SField{ "extinction", &SFogOverride::extinction },
		SField{ "isLit", &SFogOverride::isLit },
	};
};

template <>
struct SDescription<SForgotten> final
{
	static constexpr std::tuple fields{ SField{ "one", &SForgotten::one } };
};

template <>
struct SDescription<STwice> final
{
	static constexpr std::tuple fields{ SField{ "one", &STwice::one }, SField{ "one", &STwice::two } };
};

template <>
struct SDescription<SFormer> final
{
	static constexpr std::tuple fields{ SField{ "one", &SFormer::one }, SField{ "two", &SFormer::two, { .formerly = "one" } } };
};

template <>
struct SDescription<SBlockAndValue> final
{
	static constexpr std::tuple fields{ SField{ "one", &SBlockAndValue::one }, SField{ "one.two", &SBlockAndValue::two } };
};
} // namespace Tge::Reflection

namespace
{
using namespace Tge::Reflection;

// What GetTypeInfo asserts, on descriptions that are wrong: used, each would end the build.
static_assert(Impl::HasRowForEveryMember<SPlace>() && Impl::HasNamesOfTheirOwn<SPlace>());
static_assert(!Impl::HasRowForEveryMember<SForgotten>());
static_assert(!Impl::HasNamesOfTheirOwn<STwice>());
static_assert(!Impl::HasNamesOfTheirOwn<SFormer>());
static_assert(!Impl::HasNamesOfTheirOwn<SBlockAndValue>());

static_assert(NumMembers<SFog> == 4u);
static_assert(NumMembers<SPlace> == 7u);

// The whole of a type is there to the compiler.
static_assert(GetTypeInfo<SPlace>().fields[1].name == "extinction");
static_assert(GetTypeInfo<SPlace>().fields[1].meta.unit == "/m");
static_assert(&GetTypeInfo<SPlace const>() == &GetTypeInfo<SPlace>());
} // namespace

//////////////////////////////////////////////////////////////////////////
TEST(Reflection, AnInlinedMembersFieldsAreItsOwners)
{
	STypeInfo const& type{ GetTypeInfo<SPlace>() };
	SPlace           place{};

	place.fog.extinction = 0.5f;

	ASSERT_EQ(type.fields.size(), 10u);
	EXPECT_EQ(*static_cast<float const*>(GetFieldValue(*FindField(type, "extinction"), &place)), 0.5f);

	*static_cast<uint32_t*>(GetFieldValue(*FindField(type, "count"), static_cast<void*>(&place))) = 5u;

	EXPECT_EQ(place.count, 5u);
}

//////////////////////////////////////////////////////////////////////////
TEST(Reflection, AFieldIsFoundByItsFormerNameToo)
{
	STypeInfo const& type{ GetTypeInfo<SPlace>() };

	EXPECT_EQ(FindField(type, "density"), FindField(type, "extinction"));
	EXPECT_EQ(FindField(type, "fog"), nullptr);
	EXPECT_EQ(&FindField(type, "keys")->pType->pList->getElementType(), &GetTypeInfo<SKey>());
	EXPECT_EQ(&FindField(type, "inside")->pType->pList->getElementType(), &type);
	EXPECT_EQ(FindField(type, ""), nullptr);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: leave lists out of AreListsEqual's loop, and the two are equal but for a key.
TEST(Reflection, TwoValuesAreEqualByEveryField)
{
	SPlace left{};
	left.name  = "hill";
	left.other = SFog{ .extinction = 0.1f };
	left.keys  = { SKey{ 0.75f, 2.0f } };
	left.inside.emplace_back().count = 7u;

	SPlace right{ left };

	EXPECT_TRUE(AreEqual(left, right));

	right.inside[0].count = 6u;
	EXPECT_FALSE(AreEqual(left, right));

	right = left;
	right.keys[0].value = 3.0f;
	EXPECT_FALSE(AreEqual(left, right));

	right = left;
	right.other.reset();
	EXPECT_FALSE(AreEqual(left, right));

	right = left;
	right.fog.extinction = -0.0f;
	left.fog.extinction  = 0.0f;
	EXPECT_TRUE(AreEqual(left, right));
}

//////////////////////////////////////////////////////////////////////////
TEST(Reflection, AValueIsCopiedWithoutKnowingItsType)
{
	SPlace from{};
	from.name = "hill";
	from.fog.isLit = true;
	from.keys = { SKey{}, SKey{ 1.0f, 2.0f } };
	from.inside.emplace_back().other.emplace();

	SPlace to{};
	to.name  = "valley";
	to.other = SFog{};
	to.keys  = { SKey{ 9.0f, 9.0f }, SKey{}, SKey{} };

	Assign(GetTypeInfo<SPlace>(), &to, &from);

	EXPECT_TRUE(AreEqual(to, from));
	EXPECT_FALSE(to.other.has_value());

	Assign(GetTypeInfo<SPlace>(), &to, &to);
	EXPECT_TRUE(AreEqual(to, from));
}

//////////////////////////////////////////////////////////////////////////
TEST(Reflection, AFaultIsNamedByWhereItIs)
{
	SPlace     place{};
	auto const describe = [](SPlace const& value)
	{
		std::optional<SFault> const fault{ FindFault(value) };

		return fault.has_value() ? std::format("{}: {}", fault->path, fault->message) : std::string{};
	};

	EXPECT_EQ(describe(place), "");
	EXPECT_TRUE(IsValid(place));

	place.count = 8u;
	EXPECT_EQ(describe(place), "count: is not under 8");

	place.count = 1u;
	place.inside.resize(2u);
	place.inside[1].other = SFog{ .albedo = Tge::Math::Vec3{ 0.5f, 1.5f, 0.5f } };
	EXPECT_EQ(describe(place), "inside[1].other.albedo: is over 1");

	place.inside[1].other = SFog{ .enabled = true, .extinction = 0.0f };
	EXPECT_EQ(describe(place), "inside[1].other: is enabled and none");

	place.inside.clear();
	place.fog.extinction = std::numeric_limits<float>::infinity();
	EXPECT_EQ(describe(place), "extinction: is not finite");
	EXPECT_FALSE(IsValid(place));

	// A list's field states the range of each number in it.
	place.fog.extinction = 0.0f;
	place.keys = { SKey{}, SKey{ 0.75f, -1.0f } };
	EXPECT_EQ(describe(place), "keys[1].value: is under 0");

	// In a float's own type: the one nearest to 0.7 is under it.
	place.keys = { SKey{ .at = 0.7f } };
	EXPECT_EQ(describe(place), "");
	place.keys = { SKey{ .at = 0.6999999f } };
	EXPECT_EQ(describe(place), "keys[0].at: is under 0.7");
}

//////////////////////////////////////////////////////////////////////////
// Negative control: compare the types' names instead of the types, and a shape is put where a number is.
TEST(Reflection, AnOverrideStatesWhatDiffersAndIsPutOnAnotherValue)
{
	SFog const base{};
	SFog const live{ .extinction = 0.5f, .isLit = true };

	SFogOverride override{ .index = 4u };

	EXPECT_FALSE(StateDifferences(override, base, base));
	EXPECT_FALSE(override.extinction.has_value());

	EXPECT_TRUE(StateDifferences(override, live, base));
	EXPECT_EQ(override.extinction, 0.5f);
	EXPECT_FALSE(override.enabled.has_value());
	EXPECT_FALSE(override.isLit.has_value());  // of another type there

	SFog other{ .enabled = true, .extinction = 0.1f };
	ApplyStated(override, other);

	EXPECT_EQ(other.extinction, 0.5f);
	EXPECT_TRUE(other.enabled);
	EXPECT_FALSE(other.isLit.has_value());
	EXPECT_EQ(override.index, 4u);
}
