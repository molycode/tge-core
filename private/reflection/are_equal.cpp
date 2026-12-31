#include <tge/reflection/are_equal.hpp>

#include <tge/math/types.hpp>
#include <tge/reflection/raw_value.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

namespace Tge::Reflection
{
namespace
{
//////////////////////////////////////////////////////////////////////////
template <typename T>
bool AreEqualAs(void const* const pLeft, void const* const pRight)
{
	return *static_cast<T const*>(pLeft) == *static_cast<T const*>(pRight);
}

//////////////////////////////////////////////////////////////////////////
bool AreOptionalsEqual(SOptionalInfo const& optional, void const* const pLeft, void const* const pRight)
{
	void const* const pLeftHeld{ optional.getHeld(pLeft) };
	void const* const pRightHeld{ optional.getHeld(pRight) };

	return ((pLeftHeld != nullptr) && (pRightHeld != nullptr)) ? AreEqual(*optional.pHeld, pLeftHeld, pRightHeld) : (pLeftHeld == pRightHeld);
}

//////////////////////////////////////////////////////////////////////////
bool AreListsEqual(SListInfo const& list, void const* const pLeft, void const* const pRight)
{
	size_t const size{ list.getSize(pLeft) };
	bool         areEqual{ size == list.getSize(pRight) };

	for (size_t index{ 0u }; (index < size) && areEqual; ++index)
	{
		areEqual = AreEqual(list.getElementType(), list.getElement(pLeft, index), list.getElement(pRight, index));
	}

	return areEqual;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
bool AreEqual(STypeInfo const& type, void const* const pLeft, void const* const pRight)
{
	bool areEqual{ false };

	switch (type.kind)
	{
		case EKind::Bool:
		{
			areEqual = AreEqualAs<bool>(pLeft, pRight);
			break;
		}
		case EKind::UInt8:
		{
			areEqual = AreEqualAs<uint8_t>(pLeft, pRight);
			break;
		}
		case EKind::Int32:
		{
			areEqual = AreEqualAs<int32_t>(pLeft, pRight);
			break;
		}
		case EKind::UInt32:
		{
			areEqual = AreEqualAs<uint32_t>(pLeft, pRight);
			break;
		}
		case EKind::Float:
		{
			areEqual = AreEqualAs<float>(pLeft, pRight);
			break;
		}
		case EKind::Vec2:
		{
			areEqual = AreEqualAs<Math::Vec2>(pLeft, pRight);
			break;
		}
		case EKind::Vec3:
		{
			areEqual = AreEqualAs<Math::Vec3>(pLeft, pRight);
			break;
		}
		case EKind::Vec4:
		{
			areEqual = AreEqualAs<Math::Vec4>(pLeft, pRight);
			break;
		}
		case EKind::Quat:
		{
			areEqual = AreEqualAs<Math::Quat>(pLeft, pRight);
			break;
		}
		case EKind::Text:
		{
			areEqual = AreEqualAs<std::string>(pLeft, pRight);
			break;
		}
		case EKind::Raw:
		{
			areEqual = AreEqualAs<SRawValue>(pLeft, pRight);
			break;
		}
		case EKind::Coded:
		{
			areEqual = type.pCoded->areEqual(pLeft, pRight);
			break;
		}
		case EKind::Enum:
		{
			areEqual = type.pEnum->getNumber(pLeft) == type.pEnum->getNumber(pRight);
			break;
		}
		case EKind::Optional:
		{
			areEqual = AreOptionalsEqual(*type.pOptional, pLeft, pRight);
			break;
		}
		case EKind::List:
		{
			areEqual = AreListsEqual(*type.pList, pLeft, pRight);
			break;
		}
		case EKind::Row:
		case EKind::Object:
		{
			areEqual = std::ranges::all_of(type.fields, [pLeft, pRight](SFieldInfo const& field)
			                               { return AreEqual(*field.pType, GetFieldValue(field, pLeft), GetFieldValue(field, pRight)); });
			break;
		}
		case EKind::StandIn:
		{
			areEqual = type.pStandIn->areEqual(pLeft, pRight);
			break;
		}
	}

	return areEqual;
}

namespace Impl
{
//////////////////////////////////////////////////////////////////////////
bool AreStandInsEqual(STypeInfo const& type, void const* const pLeft, void const* const pRight)
{
	return AreEqual(type, pLeft, pRight);
}
} // namespace Impl
} // namespace Tge::Reflection
