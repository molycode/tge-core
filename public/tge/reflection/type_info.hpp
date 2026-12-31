#pragma once

#include <tge/reflection/coded_info.hpp>
#include <tge/reflection/enum_info.hpp>
#include <tge/reflection/field_info.hpp>
#include <tge/reflection/kind.hpp>
#include <tge/reflection/list_info.hpp>
#include <tge/reflection/optional_info.hpp>
#include <tge/reflection/stand_in_info.hpp>

#include <cstddef>
#include <span>
#include <string_view>

namespace Tge::Reflection
{
// A type as data, for code that knows none: made by the compiler from the type's description, constant, and one for a type, so that its address
// tells it from any other. One that no code has, a game's in a tool, is made at run time (Serialization::CMadeType) and is the same to whoever goes by it. Which of the `p...` are there is the kind's to say.
struct STypeInfo final
{
	std::string_view            name{};  // empty for what is not described: a number, a list
	EKind                       kind{ EKind::Object };
	bool                        isOneTaken{ false };  // of a row, SDescription's
	size_t                      size{ 0u };
	std::span<SFieldInfo const> fields{};  // a row's and an object's, those of an inlined member among them
	SEnumInfo const*            pEnum{ nullptr };
	SCodedInfo const*           pCoded{ nullptr };
	SOptionalInfo const*        pOptional{ nullptr };
	SListInfo const*            pList{ nullptr };
	SStandInInfo const*         pStandIn{ nullptr };

	void const*      (*getDefault)(STypeInfo const& type){ nullptr };  // made at the first use
	void*            (*create)(STypeInfo const& type){ nullptr };      // a default one, for whoever has nowhere to put it: CValue
	void             (*destroy)(void* pValue){ nullptr };  // of what `create` made
	std::string_view (*getFault)(void const* pValue){ nullptr };  // none where the type has no rules between its fields
	void const*        pMaker{ nullptr };  // of a type made at run time, whose own functions find it by this
};

//////////////////////////////////////////////////////////////////////////
inline void const* GetDefault(STypeInfo const& type)
{
	return type.getDefault(type);
}
} // namespace Tge::Reflection
