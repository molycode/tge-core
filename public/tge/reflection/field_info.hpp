#pragma once

#include <tge/reflection/field_meta.hpp>

#include <cstddef>
#include <string_view>

namespace Tge::Reflection
{
struct STypeInfo;

// A field as data: what a row of its type's description says, and the way to its value.
struct SFieldInfo final
{
	std::string_view name{};
	STypeInfo const* pType{ nullptr };
	void const*    (*getValue)(SFieldInfo const& field, void const* pOwner){ nullptr };
	SFieldMeta       meta{};
	size_t           index{ 0u };  // its place among its type's fields
};

//////////////////////////////////////////////////////////////////////////
inline void const* GetFieldValue(SFieldInfo const& field, void const* const pOwner)
{
	return field.getValue(field, pOwner);
}

//////////////////////////////////////////////////////////////////////////
inline void* GetFieldValue(SFieldInfo const& field, void* const pOwner)
{
	return const_cast<void*>(field.getValue(field, pOwner));
}
} // namespace Tge::Reflection
