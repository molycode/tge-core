#pragma once

#include <tge/reflection/field_meta.hpp>

#include <string_view>

namespace Tge::Reflection
{
// A row of a description: a member and the name files and people know it by. A name with a dot in it is a key in a block: `bloom.enabled`.
template <typename TOwner, typename TMember>
struct SField final
{
	using TFieldOwner = TOwner;
	using TFieldValue = TMember;

	std::string_view  name{};
	TMember TOwner::* member{ nullptr };
	SFieldMeta        meta{};
};

template <typename TOwner, typename TMember>
SField(char const*, TMember TOwner::*) -> SField<TOwner, TMember>;

template <typename TOwner, typename TMember>
SField(char const*, TMember TOwner::*, SFieldMeta) -> SField<TOwner, TMember>;
} // namespace Tge::Reflection
