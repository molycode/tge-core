#pragma once

#include <tge/reflection/field_meta.hpp>

#include <string_view>

namespace Tge::Reflection
{
struct STypeInfo;

// A field as data: what a row of its type's description says, and the way to its value.
struct SFieldInfo final
{
	std::string_view name{};
	STypeInfo const* pType{ nullptr };
	void const*    (*getValue)(void const* pOwner){ nullptr };
	SFieldMeta       meta{};
};

//////////////////////////////////////////////////////////////////////////
inline void const* GetFieldValue(SFieldInfo const& field, void const* const pOwner)
{
	return field.getValue(pOwner);
}

//////////////////////////////////////////////////////////////////////////
inline void* GetFieldValue(SFieldInfo const& field, void* const pOwner)
{
	return const_cast<void*>(field.getValue(pOwner));
}
} // namespace Tge::Reflection
