#pragma once

#include <cstddef>
#include <optional>
#include <type_traits>
#include <utility>

namespace Tge::Reflection
{
namespace Impl
{
template <typename T>
inline constexpr bool IsOptional{ false };

template <typename T>
inline constexpr bool IsOptional<std::optional<T>>{ true };

// Turns into whatever a member is, and is never asked to. An optional would take it both as itself and as what it holds, so it is left the second.
struct SAnything final
{
	template <typename T>
		requires(!IsOptional<T>)
	operator T() const noexcept
	{
		std::unreachable();
	}
};

template <typename T, size_t... Members>
consteval bool IsMadeOf(std::index_sequence<Members...>)
{
	return requires { T{ (static_cast<void>(Members), SAnything{})... }; };
}

template <typename T, size_t NumMembers>
consteval size_t CountMembers()
{
	size_t numMembers{ 0u };

	if constexpr (IsMadeOf<T>(std::make_index_sequence<NumMembers + 1u>{}))
	{
		numMembers = CountMembers<T, NumMembers + 1u>();
	}
	else
	{
		numMembers = NumMembers;
	}

	return numMembers;
}
} // namespace Impl

// How many members a plain struct has: as many as the values it can be made of. It is what tells a member that nobody described.
template <typename T>
	requires std::is_aggregate_v<T>
inline constexpr size_t NumMembers{ Impl::CountMembers<T, 0u>() };
} // namespace Tge::Reflection
