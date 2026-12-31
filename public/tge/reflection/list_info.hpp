#pragma once

#include <cstddef>

namespace Tge::Reflection
{
struct STypeInfo;

struct SListInfo final
{
	STypeInfo const& (*getElementType)(){ nullptr };  // by a function, as a type may hold a list of itself
	size_t         (*getSize)(void const* pList){ nullptr };
	void const*    (*getElement)(void const* pList, size_t index){ nullptr };
	void*          (*append)(void* pList){ nullptr };  // a default one, and where it is
	void           (*removeLast)(void* pList){ nullptr };
	void           (*clear)(void* pList){ nullptr };
};
} // namespace Tge::Reflection
