#pragma once

namespace Tge::Reflection
{
// A row of a description whose member is an object of its own, and whose fields are read, written and shown as its owner's.
template <typename TOwner, typename TMember>
struct SInlined final
{
	using TFieldOwner = TOwner;
	using TFieldValue = TMember;

	TMember TOwner::* member{ nullptr };
};

template <typename TOwner, typename TMember>
SInlined(TMember TOwner::*) -> SInlined<TOwner, TMember>;
} // namespace Tge::Reflection
