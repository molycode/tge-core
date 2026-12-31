#pragma once

namespace Tge::Reflection
{
struct STypeInfo;

struct SOptionalInfo final
{
	STypeInfo const* pHeld{ nullptr };
	void const*    (*getHeld)(void const* pOptional){ nullptr };  // none where it is empty
	void*          (*emplace)(void* pOptional){ nullptr };        // a default one, and where it is
	void           (*reset)(void* pOptional){ nullptr };
};
} // namespace Tge::Reflection
