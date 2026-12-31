#include <tge/reflection/overrides.hpp>

#include <tge/reflection/are_equal.hpp>
#include <tge/reflection/assign.hpp>
#include <tge/reflection/find_field.hpp>

namespace Tge::Reflection
{
namespace
{
//////////////////////////////////////////////////////////////////////////
// The field of the type that the override's stands for, none for one of its own.
SFieldInfo const* FindOverridden(SFieldInfo const& stated, STypeInfo const& type)
{
	SFieldInfo const* const pField{ (stated.pType->kind == EKind::Optional) ? FindField(type, stated.name) : nullptr };

	return ((pField != nullptr) && (pField->pType == stated.pType->pOptional->pHeld)) ? pField : nullptr;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
bool StateDifferences(STypeInfo const& overrideType, void* const pOverride, STypeInfo const& type, void const* const pValue, void const* const pBase)
{
	bool isAnyStated{ false };

	for (SFieldInfo const& stated : overrideType.fields)
	{
		SFieldInfo const* const pField{ FindOverridden(stated, type) };

		if ((pField != nullptr) && !AreEqual(*pField->pType, GetFieldValue(*pField, pValue), GetFieldValue(*pField, pBase)))
		{
			Assign(*pField->pType, stated.pType->pOptional->emplace(GetFieldValue(stated, pOverride)), GetFieldValue(*pField, pValue));
			isAnyStated = true;
		}
	}

	return isAnyStated;
}

//////////////////////////////////////////////////////////////////////////
void ApplyStated(STypeInfo const& overrideType, void const* const pOverride, STypeInfo const& type, void* const pValue)
{
	for (SFieldInfo const& stated : overrideType.fields)
	{
		SFieldInfo const* const pField{ FindOverridden(stated, type) };
		void const* const       pHeld{ (pField != nullptr) ? stated.pType->pOptional->getHeld(GetFieldValue(stated, pOverride)) : nullptr };

		if (pHeld != nullptr)
		{
			Assign(*pField->pType, GetFieldValue(*pField, pValue), pHeld);
		}
	}
}
} // namespace Tge::Reflection
