#pragma once

#include <tge/reflection/description.hpp>
#include <tge/reflection/num_members.hpp>
#include <tge/reflection/raw_value.hpp>
#include <tge/reflection/type_info.hpp>

#include <tge/math/types.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace Tge::Reflection
{
namespace Impl
{
// Reflection::AreEqual, which is declared by what this header defines.
bool AreStandInsEqual(STypeInfo const& type, void const* pLeft, void const* pRight);

template <typename T>
struct STypeInfoOf;

template <typename T>
inline constexpr bool IsList{ false };

template <typename T>
inline constexpr bool IsList<std::vector<T>>{ true };

template <typename TRow>
inline constexpr bool IsInlined{ false };

template <typename TOwner, typename TMember>
inline constexpr bool IsInlined<SInlined<TOwner, TMember>>{ true };

template <typename T>
using TFields = std::remove_cvref_t<decltype(SDescription<T>::fields)>;

template <typename T, size_t Row>
using TValueOfRow = typename std::tuple_element_t<Row, TFields<T>>::TFieldValue;

//////////////////////////////////////////////////////////////////////////
template <typename T>
consteval EKind GetKind()
{
	EKind kind{ EKind::Object };

	if constexpr (std::same_as<T, bool>)
	{
		kind = EKind::Bool;
	}
	else if constexpr (std::same_as<T, uint8_t>)
	{
		kind = EKind::UInt8;
	}
	else if constexpr (std::same_as<T, int32_t>)
	{
		kind = EKind::Int32;
	}
	else if constexpr (std::same_as<T, uint32_t>)
	{
		kind = EKind::UInt32;
	}
	else if constexpr (std::same_as<T, float>)
	{
		kind = EKind::Float;
	}
	else if constexpr (std::same_as<T, Math::Vec2>)
	{
		kind = EKind::Vec2;
	}
	else if constexpr (std::same_as<T, Math::Vec3>)
	{
		kind = EKind::Vec3;
	}
	else if constexpr (std::same_as<T, Math::Vec4>)
	{
		kind = EKind::Vec4;
	}
	else if constexpr (std::same_as<T, Math::Quat>)
	{
		kind = EKind::Quat;
	}
	else if constexpr (std::same_as<T, std::string>)
	{
		kind = EKind::Text;
	}
	else if constexpr (std::same_as<T, SRawValue>)
	{
		kind = EKind::Raw;
	}
	else if constexpr (IsOptional<T>)
	{
		kind = EKind::Optional;
	}
	else if constexpr (IsList<T>)
	{
		kind = EKind::List;
	}
	else if constexpr (HasTextForm<T>)
	{
		kind = EKind::Coded;
	}
	else if constexpr (HasNames<T>)
	{
		kind = EKind::Enum;
	}
	else if constexpr (HasStandIn<T>)
	{
		kind = EKind::StandIn;
	}
	else
	{
		static_assert(HasFields<T>, "A type without a description: specialise Tge::Reflection::SDescription beside it");
		kind = IsRow<T> ? EKind::Row : EKind::Object;
	}

	return kind;
}

//////////////////////////////////////////////////////////////////////////
// How many fields the rows stand for, those of inlined members counted by their own.
template <typename T>
consteval size_t CountFields()
{
	return []<size_t... Rows>(std::index_sequence<Rows...>)
	{
		return (size_t{ 0u } + ... + []()
		{
			size_t numFields{ 1u };

			if constexpr (IsInlined<std::tuple_element_t<Rows, TFields<T>>>)
			{
				numFields = CountFields<TValueOfRow<T, Rows>>();
			}

			return numFields;
		}());
	}(std::make_index_sequence<std::tuple_size_v<TFields<T>>>{});
}

//////////////////////////////////////////////////////////////////////////
template <typename T>
void const* GetItself(void const* const pOwner)
{
	return pOwner;
}

//////////////////////////////////////////////////////////////////////////
template <typename T, size_t Row, void const* (*GetOwner)(void const*)>
void const* GetMember(void const* const pRoot)
{
	return &(static_cast<T const*>(GetOwner(pRoot))->*std::get<Row>(SDescription<T>::fields).member);
}

//////////////////////////////////////////////////////////////////////////
template <void const* (*GetValue)(void const*)>
void const* GetValueOfField(SFieldInfo const&, void const* const pRoot)
{
	return GetValue(pRoot);
}

//////////////////////////////////////////////////////////////////////////
// Whether the description has a row a member. What is no plain struct is taken at its word.
template <typename T>
consteval bool HasRowForEveryMember()
{
	bool hasRows{ true };

	if constexpr (std::is_aggregate_v<T>)
	{
		hasRows = NumMembers<T> == std::tuple_size_v<TFields<T>>;
	}

	return hasRows;
}

//////////////////////////////////////////////////////////////////////////
// Whether the fields are of one type that a file has as one value and no list.
template <typename T>
consteval bool HaveOneSimpleType()
{
	return []<size_t... Rows>(std::index_sequence<Rows...>)
	{
		using TFirst = TValueOfRow<T, 0u>;

		return (std::same_as<TFirst, TValueOfRow<T, Rows>> && ...) && (std::is_arithmetic_v<TFirst> || std::is_enum_v<TFirst> || std::same_as<TFirst, std::string>);
	}(std::make_index_sequence<std::tuple_size_v<TFields<T>>>{});
}

//////////////////////////////////////////////////////////////////////////
template <typename T, void const* (*GetOwner)(void const*), size_t NumFields>
constexpr void AddFields(std::array<SFieldInfo, NumFields>& fields, size_t& numAdded)
{
	[&]<size_t... Rows>(std::index_sequence<Rows...>)
	{
		([&]()
		{
			if constexpr (IsInlined<std::tuple_element_t<Rows, TFields<T>>>)
			{
				static_assert(HasRowForEveryMember<TValueOfRow<T, Rows>>(), "A member of the inlined type has no row in its description, or it has a row too many");

				AddFields<TValueOfRow<T, Rows>, &GetMember<T, Rows, GetOwner>>(fields, numAdded);
			}
			else
			{
				auto const& row{ std::get<Rows>(SDescription<T>::fields) };

				fields[numAdded] = SFieldInfo{ row.name, &STypeInfoOf<TValueOfRow<T, Rows>>::value, &GetValueOfField<&GetMember<T, Rows, GetOwner>>, row.meta, numAdded };
				++numAdded;
			}
		}(), ...);
	}(std::make_index_sequence<std::tuple_size_v<TFields<T>>>{});
}

//////////////////////////////////////////////////////////////////////////
template <size_t NumFields>
consteval bool HaveNamesOfTheirOwn(std::array<SFieldInfo, NumFields> const& fields)
{
	bool areOwn{ true };

	for (size_t left{ 0u }; left < NumFields; ++left)
	{
		areOwn = areOwn && !fields[left].name.empty();

		for (size_t right{ 0u }; right < NumFields; ++right)
		{
			std::string_view const former{ fields[left].meta.formerly };

			// A name is a value or a block with values in it. A former one may be a block's now: a number that became one.
			bool const isBlockOfOther{ fields[right].name.starts_with(fields[left].name) && fields[right].name.substr(fields[left].name.size()).starts_with('.') };

			areOwn = areOwn && !isBlockOfOther && ((left == right) || (fields[left].name != fields[right].name)) && (former.empty() || (former != fields[right].name))
			      && ((left == right) || former.empty() || (former != fields[right].meta.formerly));
		}
	}

	return areOwn;
}

//////////////////////////////////////////////////////////////////////////
template <typename T>
consteval auto MakeFields()
{
	std::array<SFieldInfo, CountFields<T>()> fields{};
	size_t                                   numAdded{ 0u };

	AddFields<T, &GetItself<T>>(fields, numAdded);

	return fields;
}

//////////////////////////////////////////////////////////////////////////
// Whether no two rows of the description have one name, former ones among them.
template <typename T>
consteval bool HasNamesOfTheirOwn()
{
	return HaveNamesOfTheirOwn(MakeFields<T>());
}

//////////////////////////////////////////////////////////////////////////
template <typename T>
consteval auto MakeEnumValues()
{
	std::array<SEnumValue, std::size(SDescription<T>::names)> values{};

	std::ranges::transform(SDescription<T>::names, values.begin(),
	                       [](auto const& named) { return SEnumValue{ named.first, static_cast<int64_t>(std::to_underlying(named.second)) }; });

	return values;
}

//////////////////////////////////////////////////////////////////////////
template <typename T>
consteval bool HasRules()
{
	bool hasRules{ HasOwnRules<T> };

	if constexpr (requires { &SDescription<T>::GetFault; })
	{
		static_assert(HasOwnRules<T>, "GetFault takes the type by const reference and returns a std::string_view, or it is never asked");
	}

	if constexpr (HasFields<T>)
	{
		[&]<size_t... Rows>(std::index_sequence<Rows...>)
		{
			([&]()
			{
				if constexpr (IsInlined<std::tuple_element_t<Rows, TFields<T>>>)
				{
					hasRules = hasRules || HasRules<TValueOfRow<T, Rows>>();
				}
			}(), ...);
		}(std::make_index_sequence<std::tuple_size_v<TFields<T>>>{});
	}

	return hasRules;
}

//////////////////////////////////////////////////////////////////////////
// Its own, else that of the first inlined member that has one.
template <typename T>
std::string_view GetFault(T const& value)
{
	std::string_view fault{};

	if constexpr (HasOwnRules<T>)
	{
		fault = SDescription<T>::GetFault(value);
	}

	[&]<size_t... Rows>(std::index_sequence<Rows...>)
	{
		([&]()
		{
			if constexpr (IsInlined<std::tuple_element_t<Rows, TFields<T>>>)
			{
				fault = fault.empty() ? GetFault(value.*std::get<Rows>(SDescription<T>::fields).member) : fault;
			}
		}(), ...);
	}(std::make_index_sequence<std::tuple_size_v<TFields<T>>>{});

	return fault;
}

template <typename T>
struct SEnumInfoOf final
{
	static constexpr auto      values{ MakeEnumValues<T>() };
	static constexpr SEnumInfo value{
		values,
		[](void const* const pValue) { return static_cast<int64_t>(std::to_underlying(*static_cast<T const*>(pValue))); },
		[](void* const pValue, int64_t const number) { *static_cast<T*>(pValue) = static_cast<T>(number); }
	};
};

template <typename T>
struct SCodedInfoOf final
{
	static constexpr SCodedInfo value{
		[](void const* const pValue) { return SDescription<T>::ToText(*static_cast<T const*>(pValue)); },
		[](std::string_view const text, void* const pValue) { return SDescription<T>::FromText(text, *static_cast<T*>(pValue)); },
		[](void const* const pLeft, void const* const pRight) { return *static_cast<T const*>(pLeft) == *static_cast<T const*>(pRight); },
		[](void* const pTo, void const* const pFrom) { *static_cast<T*>(pTo) = *static_cast<T const*>(pFrom); }
	};
};

template <typename T>
struct SOptionalInfoOf final
{
	using THeld = typename T::value_type;

	static constexpr SOptionalInfo value{
		&STypeInfoOf<THeld>::value,
		[](void const* const pOptional) -> void const*
		{
			T const& optional{ *static_cast<T const*>(pOptional) };

			return optional.has_value() ? &*optional : nullptr;
		},
		[](void* const pOptional) -> void* { return &static_cast<T*>(pOptional)->emplace(); },
		[](void* const pOptional) { static_cast<T*>(pOptional)->reset(); }
	};
};

//////////////////////////////////////////////////////////////////////////
// Not constexpr: the compiler would then want the type's information before it is made.
template <typename T>
STypeInfo const& GetElementType()
{
	return STypeInfoOf<T>::value;
}

template <typename T>
struct SListInfoOf final
{
	using TElement = typename T::value_type;

	static_assert(!std::same_as<TElement, bool>, "A std::vector<bool> has no elements to point at");

	static constexpr SListInfo value{
		&GetElementType<TElement>,
		[](void const* const pList) { return static_cast<T const*>(pList)->size(); },
		[](void const* const pList, size_t const index) -> void const* { return &(*static_cast<T const*>(pList))[index]; },
		[](void* const pList) -> void* { return &static_cast<T*>(pList)->emplace_back(); },
		[](void* const pList) { static_cast<T*>(pList)->pop_back(); },
		[](void* const pList) { static_cast<T*>(pList)->clear(); }
	};
};

template <typename T>
struct SStandInInfoOf final
{
	using TStandIn = typename SDescription<T>::TStandIn;

	static constexpr SStandInInfo value{
		&STypeInfoOf<TStandIn>::value,
		[](void const* const pValue, void* const pStandIn) { *static_cast<TStandIn*>(pStandIn) = SDescription<T>::ToStandIn(*static_cast<T const*>(pValue)); },
		[](void const* const pStandIn, void* const pValue)
		{ return SDescription<T>::FromStandIn(*static_cast<TStandIn const*>(pStandIn), *static_cast<T*>(pValue)); },
		[](void const* const pLeft, void const* const pRight)
		{
			TStandIn const left{ SDescription<T>::ToStandIn(*static_cast<T const*>(pLeft)) };
			TStandIn const right{ SDescription<T>::ToStandIn(*static_cast<T const*>(pRight)) };

			return AreStandInsEqual(STypeInfoOf<TStandIn>::value, &left, &right);
		},
		[](void* const pTo, void const* const pFrom) { *static_cast<T*>(pTo) = *static_cast<T const*>(pFrom); }
	};
};

template <typename T>
struct SFieldsOf final
{
	static constexpr auto value{ MakeFields<T>() };

	static_assert(HasNamesOfTheirOwn<T>(), "Two rows of one name, or a former name that is another row's, or a row without one");
};

//////////////////////////////////////////////////////////////////////////
template <typename T>
consteval STypeInfo MakeTypeInfo()
{
	STypeInfo info{};

	info.kind       = GetKind<T>();
	info.size       = sizeof(T);
	info.getDefault = [](STypeInfo const&) -> void const*
	{
		static T const defaults{};

		return &defaults;
	};
	info.create     = [](STypeInfo const&) -> void* { return new T{}; };
	info.destroy    = [](void* const pValue) { delete static_cast<T*>(pValue); };

	if constexpr (requires { SDescription<T>::name; })
	{
		info.name = SDescription<T>::name;
	}

	if constexpr (IsOptional<T>)
	{
		info.pOptional = &SOptionalInfoOf<T>::value;
	}
	else if constexpr (IsList<T>)
	{
		info.pList = &SListInfoOf<T>::value;
	}
	else if constexpr (HasTextForm<T>)
	{
		info.pCoded = &SCodedInfoOf<T>::value;
	}
	else if constexpr (HasNames<T>)
	{
		info.pEnum = &SEnumInfoOf<T>::value;
	}
	else if constexpr (HasStandIn<T>)
	{
		info.pStandIn = &SStandInInfoOf<T>::value;
	}
	else if constexpr (HasFields<T>)
	{
		static_assert(HasRowForEveryMember<T>(), "A member of the type has no row in its description, or it has a row too many");

		if constexpr (TakesOneForAll<T>)
		{
			static_assert(HaveOneSimpleType<T>(), "One value can stand only for fields of one type, and for no list, whose own values it would be");
		}

		info.fields     = SFieldsOf<T>::value;
		info.isOneTaken = TakesOneForAll<T>;

		if constexpr (HasRules<T>())
		{
			info.getFault = [](void const* const pValue) { return GetFault(*static_cast<T const*>(pValue)); };
		}
	}

	return info;
}

template <typename T>
struct STypeInfoOf final
{
	static constexpr STypeInfo value{ MakeTypeInfo<T>() };
};
} // namespace Impl

//////////////////////////////////////////////////////////////////////////
template <typename T>
constexpr STypeInfo const& GetTypeInfo()
{
	return Impl::STypeInfoOf<std::remove_cv_t<T>>::value;
}
} // namespace Tge::Reflection
