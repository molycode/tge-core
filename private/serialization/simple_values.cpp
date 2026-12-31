#include "simple_values.hpp"

#include <tge/assert.hpp>
#include <tge/math/types.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <span>
#include <string_view>

namespace Tge::Serialization::Impl
{
namespace
{
using Json::EKind;
using Json::SNode;
using Reflection::STypeInfo;

//////////////////////////////////////////////////////////////////////////
std::string ReadBool(SNode const& node, void* const pValue)
{
	bool const isBool{ node.kind == EKind::Bool };

	if (isBool)
	{
		*static_cast<bool*>(pValue) = node.isTrue;
	}

	return isBool ? std::string{} : std::string{ "is neither true nor false" };
}

//////////////////////////////////////////////////////////////////////////
template <typename T>
std::string ReadWhole(SNode const& node, void* const pValue)
{
	constexpr int64_t Least{ std::numeric_limits<T>::min() };
	constexpr int64_t Most{ std::numeric_limits<T>::max() };

	int64_t    number{ 0 };
	bool const isTaken{ Json::ToNumber(node, number) && (number >= Least) && (number <= Most) };

	if (isTaken)
	{
		*static_cast<T*>(pValue) = static_cast<T>(number);
	}

	return isTaken ? std::string{} : std::format("is no whole number from {} to {}", Least, Most);
}

//////////////////////////////////////////////////////////////////////////
std::string ReadFloat(SNode const& node, void* const pValue)
{
	bool const isTaken{ Json::ToNumber(node, *static_cast<float*>(pValue)) };

	return isTaken ? std::string{} : std::string{ (node.kind == EKind::Number) ? "is a number past what a float holds" : "is no number" };
}

//////////////////////////////////////////////////////////////////////////
std::string ReadFloats(SNode const& node, std::span<float* const> const components)
{
	bool   isTaken{ (node.kind == EKind::List) && (node.numChildren == components.size()) };
	size_t index{ 0u };

	for (SNode const* pChild{ node.pFirst }; (pChild != nullptr) && isTaken; pChild = pChild->pNext)
	{
		isTaken = Json::ToNumber(*pChild, *components[index]);
		++index;
	}

	return isTaken ? std::string{} : std::format("is no list of {} numbers", components.size());
}

//////////////////////////////////////////////////////////////////////////
template <typename TVector>
std::string ReadVector(SNode const& node, void* const pValue)
{
	TVector& vector{ *static_cast<TVector*>(pValue) };
	float*   components[TVector::length()]{};

	for (int index{ 0 }; index < TVector::length(); ++index)
	{
		components[index] = &vector[index];
	}

	return ReadFloats(node, components);
}

//////////////////////////////////////////////////////////////////////////
// Its real part comes last.
std::string ReadQuat(SNode const& node, void* const pValue)
{
	Math::Quat&  quat{ *static_cast<Math::Quat*>(pValue) };
	float* const components[4]{ &quat.x, &quat.y, &quat.z, &quat.w };

	return ReadFloats(node, components);
}

//////////////////////////////////////////////////////////////////////////
std::string ReadText(SNode const& node, void* const pValue)
{
	bool const isText{ node.kind == EKind::Text };

	if (isText)
	{
		*static_cast<std::string*>(pValue) = node.text;
	}

	return isText ? std::string{} : std::string{ "is no text" };
}

//////////////////////////////////////////////////////////////////////////
std::string ReadCoded(SNode const& node, STypeInfo const& type, void* const pValue)
{
	bool const isTaken{ (node.kind == EKind::Text) && type.pCoded->fromText(node.text, pValue) };

	return isTaken ? std::string{} : std::format("is no {}", type.name);
}

//////////////////////////////////////////////////////////////////////////
std::string ReadEnum(SNode const& node, STypeInfo const& type, void* const pValue)
{
	std::span<Reflection::SEnumValue const> const values{ type.pEnum->values };

	auto const  found{ std::ranges::find(values, node.text, &Reflection::SEnumValue::name) };
	bool const  isTaken{ (node.kind == EKind::Text) && (found != values.end()) };
	std::string fault{};

	if (isTaken)
	{
		type.pEnum->setNumber(pValue, found->number);
	}
	else
	{
		fault = std::format("is no {}, which are", type.name);

		for (Reflection::SEnumValue const& value : values)
		{
			fault += std::format("{} '{}'", (&value == &values.front()) ? "" : ",", value.name);
		}
	}

	return fault;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
std::string ReadSimpleValue(SNode const& node, STypeInfo const& type, void* const pValue)
{
	std::string fault{};

	switch (type.kind)
	{
		case Reflection::EKind::Bool:
		{
			fault = ReadBool(node, pValue);
			break;
		}
		case Reflection::EKind::UInt8:
		{
			fault = ReadWhole<uint8_t>(node, pValue);
			break;
		}
		case Reflection::EKind::Int32:
		{
			fault = ReadWhole<int32_t>(node, pValue);
			break;
		}
		case Reflection::EKind::UInt32:
		{
			fault = ReadWhole<uint32_t>(node, pValue);
			break;
		}
		case Reflection::EKind::Float:
		{
			fault = ReadFloat(node, pValue);
			break;
		}
		case Reflection::EKind::Vec2:
		{
			fault = ReadVector<Math::Vec2>(node, pValue);
			break;
		}
		case Reflection::EKind::Vec3:
		{
			fault = ReadVector<Math::Vec3>(node, pValue);
			break;
		}
		case Reflection::EKind::Vec4:
		{
			fault = ReadVector<Math::Vec4>(node, pValue);
			break;
		}
		case Reflection::EKind::Quat:
		{
			fault = ReadQuat(node, pValue);
			break;
		}
		case Reflection::EKind::Text:
		{
			fault = ReadText(node, pValue);
			break;
		}
		case Reflection::EKind::Coded:
		{
			fault = ReadCoded(node, type, pValue);
			break;
		}
		case Reflection::EKind::Enum:
		{
			fault = ReadEnum(node, type, pValue);
			break;
		}
		case Reflection::EKind::Raw:
		case Reflection::EKind::Optional:
		case Reflection::EKind::List:
		case Reflection::EKind::Row:
		case Reflection::EKind::Object:
		case Reflection::EKind::StandIn:
		{
			TGE_ASSERT(false, "A value that holds others is the reader's to read");
			break;
		}
	}

	return fault;
}
} // namespace Tge::Serialization::Impl
