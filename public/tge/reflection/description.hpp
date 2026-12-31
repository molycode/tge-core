#pragma once

#include <tge/reflection/field.hpp>
#include <tge/reflection/inlined.hpp>

#include <concepts>
#include <string>
#include <string_view>

namespace Tge::Reflection
{
// What a type says of itself, once and beside it, for files, panels and whatever else goes by its fields (docs/reflection.md). Specialised with a
// `name`, which is never the C++ one, so that code can be renamed, and one of these:
//   fields   a std::tuple of SField and SInlined, one a member. `isRow` beside it has the fields known by their place, and `isOneTaken` a value
//            alone taken for all of them where they are of one type and equal
//   names    a std::array of std::pair, an enum's names and values
//   ToText, FromText   for a value that is a text in a file
//   TStandIn, ToStandIn, FromStandIn   for a type that keeps its members to itself
// GetFault, optional beside fields, says what is wrong between them, empty for nothing.
template <typename T>
struct SDescription;

template <typename T>
concept HasFields = requires { SDescription<T>::fields; };

template <typename T>
concept HasNames = requires { SDescription<T>::names; };

template <typename T>
concept HasTextForm = requires(T const& value, T& out, std::string_view const text)
{
	{ SDescription<T>::ToText(value) } -> std::same_as<std::string>;
	{ SDescription<T>::FromText(text, out) } -> std::same_as<bool>;
};

template <typename T>
concept HasStandIn = requires { typename SDescription<T>::TStandIn; };

template <typename T>
concept HasOwnRules = requires(T const& value)
{
	{ SDescription<T>::GetFault(value) } -> std::same_as<std::string_view>;
};

template <typename T>
concept IsRow = requires { requires SDescription<T>::isRow; };

template <typename T>
concept TakesOneForAll = requires { requires SDescription<T>::isOneTaken; };
} // namespace Tge::Reflection
