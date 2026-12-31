#include <tge/reflection/assign.hpp>

#include <tge/reflection/raw_value.hpp>

#include <cstddef>
#include <cstring>
#include <string>

namespace Tge::Reflection
{
namespace
{
//////////////////////////////////////////////////////////////////////////
void AssignOther(STypeInfo const& type, void* const pTo, void const* const pFrom)
{
	switch (type.kind)
	{
		case EKind::Bool:
		case EKind::UInt8:
		case EKind::Int32:
		case EKind::UInt32:
		case EKind::Float:
		case EKind::Vec2:
		case EKind::Vec3:
		case EKind::Vec4:
		case EKind::Quat:
		case EKind::Enum:
		{
			std::memcpy(pTo, pFrom, type.size);
			break;
		}
		case EKind::Text:
		{
			*static_cast<std::string*>(pTo) = *static_cast<std::string const*>(pFrom);
			break;
		}
		case EKind::Raw:
		{
			*static_cast<SRawValue*>(pTo) = *static_cast<SRawValue const*>(pFrom);
			break;
		}
		case EKind::Coded:
		{
			type.pCoded->assign(pTo, pFrom);
			break;
		}
		case EKind::Optional:
		{
			void const* const pHeld{ type.pOptional->getHeld(pFrom) };

			if (pHeld != nullptr)
			{
				AssignOther(*type.pOptional->pHeld, type.pOptional->emplace(pTo), pHeld);
			}
			else
			{
				type.pOptional->reset(pTo);
			}

			break;
		}
		case EKind::List:
		{
			size_t const size{ type.pList->getSize(pFrom) };

			type.pList->clear(pTo);

			for (size_t index{ 0u }; index < size; ++index)
			{
				AssignOther(type.pList->getElementType(), type.pList->append(pTo), type.pList->getElement(pFrom, index));
			}

			break;
		}
		case EKind::Row:
		case EKind::Object:
		{
			for (SFieldInfo const& field : type.fields)
			{
				AssignOther(*field.pType, GetFieldValue(field, pTo), GetFieldValue(field, pFrom));
			}

			break;
		}
		case EKind::StandIn:
		{
			type.pStandIn->assign(pTo, pFrom);
			break;
		}
	}
}
} // namespace

//////////////////////////////////////////////////////////////////////////
void Assign(STypeInfo const& type, void* const pTo, void const* const pFrom)
{
	// A list is cleared before it is filled.
	if (pTo != pFrom)
	{
		AssignOther(type, pTo, pFrom);
	}
}
} // namespace Tge::Reflection
