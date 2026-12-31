#include "writer.hpp"

#include <tge/json/utf8.hpp>
#include <tge/math/types.hpp>
#include <tge/reflection/are_equal.hpp>
#include <tge/reflection/raw_value.hpp>
#include <tge/reflection/value.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <string_view>
#include <utility>

namespace Tge::Serialization::Impl
{
namespace
{
using Json::EKind;
using Json::SNode;
using Reflection::SFieldInfo;
using Reflection::STypeInfo;

//////////////////////////////////////////////////////////////////////////
bool IsInfinite(SFieldInfo const& field, void const* const pValue)
{
	return field.meta.isInfiniteTaken && (field.pType->kind == Reflection::EKind::Float)
	    && (*static_cast<float const*>(pValue) == std::numeric_limits<float>::infinity());
}

//////////////////////////////////////////////////////////////////////////
bool IsNested(Reflection::EKind const kind)
{
	return (kind != Reflection::EKind::Optional) && (kind != Reflection::EKind::StandIn) && (kind != Reflection::EKind::Bool)
	    && (kind != Reflection::EKind::Text) && (kind != Reflection::EKind::Coded) && (kind != Reflection::EKind::Enum)
	    && (kind != Reflection::EKind::Float) && (kind != Reflection::EKind::UInt8) && (kind != Reflection::EKind::Int32)
	    && (kind != Reflection::EKind::UInt32) && (kind != Reflection::EKind::Raw);
}

//////////////////////////////////////////////////////////////////////////
// Of the lists and objects in one another.
size_t GetDepth(SNode const& node)
{
	size_t deepest{ 0u };

	for (SNode const* pChild{ node.pFirst }; pChild != nullptr; pChild = pChild->pNext)
	{
		deepest = std::max(deepest, GetDepth(*pChild));
	}

	return deepest + (((node.kind == Json::EKind::List) || (node.kind == Json::EKind::Object)) ? size_t{ 1u } : size_t{ 0u });
}

//////////////////////////////////////////////////////////////////////////
// An optional name that is there and empty names nothing, as one that is not there.
bool IsEmptyName(STypeInfo const& type, void const* const pValue)
{
	void const* const pHeld{ ((type.kind == Reflection::EKind::Optional) && (type.pOptional->pHeld->kind == Reflection::EKind::Text))
		                         ? type.pOptional->getHeld(pValue) : nullptr };

	return (pHeld != nullptr) && static_cast<std::string const*>(pHeld)->empty();
}

//////////////////////////////////////////////////////////////////////////
bool AreAllOfOneValue(STypeInfo const& type, void const* const pValue)
{
	SFieldInfo const& first{ type.fields.front() };

	return std::ranges::all_of(type.fields, [&first, pValue](SFieldInfo const& field)
	                           { return AreEqual(*first.pType, GetFieldValue(first, pValue), GetFieldValue(field, pValue)); });
}
} // namespace

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteValue(STypeInfo const& type, void const* const pValue, void const* const pDefault, SPath const& path)
{
	size_t const numLevels{ IsNested(type.kind) ? size_t{ 1u } : size_t{ 0u } };
	SNode*       pNode{ nullptr };

	m_depth += numLevels;

	if (m_depth <= Json::CDocument::MaxDepth)
	{
		pNode = WriteKind(type, pValue, pDefault, path);
	}
	else
	{
		AddIssue(path, "is nested deeper than a file is read");
	}

	m_depth -= numLevels;

	return pNode;
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteKind(STypeInfo const& type, void const* const pValue, void const* const pDefault, SPath const& path)
{
	SNode* pNode{ nullptr };

	switch (type.kind)
	{
		case Reflection::EKind::Bool:
		{
			pNode = &m_document.MakeBool(*static_cast<bool const*>(pValue));
			break;
		}
		case Reflection::EKind::UInt8:
		{
			pNode = &m_document.MakeNumber(uint64_t{ *static_cast<uint8_t const*>(pValue) });
			break;
		}
		case Reflection::EKind::Int32:
		{
			pNode = &m_document.MakeNumber(int64_t{ *static_cast<int32_t const*>(pValue) });
			break;
		}
		case Reflection::EKind::UInt32:
		{
			pNode = &m_document.MakeNumber(uint64_t{ *static_cast<uint32_t const*>(pValue) });
			break;
		}
		case Reflection::EKind::Float:
		{
			pNode = WriteFloat(*static_cast<float const*>(pValue), path);
			break;
		}
		case Reflection::EKind::Vec2:
		{
			Math::Vec2 const& vector{ *static_cast<Math::Vec2 const*>(pValue) };
			float const       components[2]{ vector.x, vector.y };

			pNode = WriteFloats(components, path);
			break;
		}
		case Reflection::EKind::Vec3:
		{
			Math::Vec3 const& vector{ *static_cast<Math::Vec3 const*>(pValue) };
			float const       components[3]{ vector.x, vector.y, vector.z };

			pNode = WriteFloats(components, path);
			break;
		}
		case Reflection::EKind::Vec4:
		{
			Math::Vec4 const& vector{ *static_cast<Math::Vec4 const*>(pValue) };
			float const       components[4]{ vector.x, vector.y, vector.z, vector.w };

			pNode = WriteFloats(components, path);
			break;
		}
		case Reflection::EKind::Quat:
		{
			Math::Quat const& quat{ *static_cast<Math::Quat const*>(pValue) };
			float const       components[4]{ quat.x, quat.y, quat.z, quat.w };

			pNode = WriteFloats(components, path);
			break;
		}
		case Reflection::EKind::Text:
		{
			pNode = WriteText(*static_cast<std::string const*>(pValue), path);
			break;
		}
		case Reflection::EKind::Raw:
		{
			pNode = WriteRaw(static_cast<Reflection::SRawValue const*>(pValue)->text, path);
			break;
		}
		case Reflection::EKind::Coded:
		{
			pNode = WriteText(type.pCoded->toText(pValue), path);
			break;
		}
		case Reflection::EKind::Enum:
		{
			pNode = WriteEnum(type, pValue, path);
			break;
		}
		case Reflection::EKind::Optional:
		{
			STypeInfo const&  held{ *type.pOptional->pHeld };
			void const* const pHeld{ type.pOptional->getHeld(pValue) };

			pNode = (pHeld != nullptr) ? WriteValue(held, pHeld, Reflection::GetDefault(held), path) : &m_document.MakeNode(EKind::Null);
			break;
		}
		case Reflection::EKind::List:
		{
			pNode = WriteList(type, pValue, path);
			break;
		}
		case Reflection::EKind::Row:
		{
			pNode = WriteRow(type, pValue, pDefault, path);
			break;
		}
		case Reflection::EKind::Object:
		{
			pNode = WriteObject(type, pValue, pDefault, path);
			break;
		}
		case Reflection::EKind::StandIn:
		{
			pNode = WriteStandIn(type, pValue, path);
			break;
		}
	}

	return pNode;
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteObject(STypeInfo const& type, void const* const pValue, void const* const pDefault, SPath const& path)
{
	SNode& object{ m_document.MakeNode(EKind::Object) };

	for (SFieldInfo const& field : type.fields)
	{
		void const* const pField{ GetFieldValue(field, pValue) };
		void const* const pFieldDefault{ GetFieldValue(field, pDefault) };
		bool const        isWritten{ field.meta.isSaved && !IsEmptyName(*field.pType, pField)
			                         && ((m_scope == EScope::Everything) || (field.meta.stated != Reflection::EStated::WhereChanged)
			                             || !AreEqual(*field.pType, pField, pFieldDefault)) };

		SNode* const pNode{ isWritten ? WriteField(field, pField, pFieldDefault, SPath{ &path, field.name }) : nullptr };

		if (pNode != nullptr)
		{
			SNode*           pBlock{ &object };
			std::string_view key{ field.name };

			for (size_t dot{ key.find('.') }; dot != std::string_view::npos; dot = key.find('.'))
			{
				SNode* const pThere{ FindChild(*pBlock, key.substr(0u, dot)) };

				pBlock = (pThere != nullptr) ? pThere : &m_document.AddChild(*pBlock, key.substr(0u, dot), m_document.MakeNode(EKind::Object));
				key.remove_prefix(dot + 1u);
			}

			m_document.AddChild(*pBlock, key, *pNode);
		}
	}

	return &object;
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteField(SFieldInfo const& field, void const* const pValue, void const* const pDefault, SPath const& path)
{
	size_t const numBlocks{ static_cast<size_t>(std::ranges::count(field.name, '.')) };

	m_depth += numBlocks;

	SNode* pNode{ IsInfinite(field, pValue) ? &m_document.MakeNode(EKind::Null) : WriteValue(*field.pType, pValue, pDefault, path) };

	m_depth -= numBlocks;

	if ((pNode != nullptr) && field.meta.isPlaceCounted && (field.pType->kind == Reflection::EKind::List)
	    && (pNode->numChildren != field.pType->pList->getSize(pValue)))
	{
		AddIssue(path, "has an entry that a file cannot hold, and the others are known by their number");
		pNode = nullptr;
	}

	// Another than its default only by what no file says, it says nothing.
	bool const saysNothing{ (pNode != nullptr) && (field.pType->kind == Reflection::EKind::Object) && (pNode->numChildren == 0u)
		                    && (m_scope == EScope::Changes) && (field.meta.stated == Reflection::EStated::WhereChanged) };

	return saysNothing ? nullptr : pNode;
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteFloat(float const value, SPath const& path)
{
	SNode* pNode{ nullptr };

	if (std::isfinite(value))
	{
		pNode = &m_document.MakeNumber(value);
	}
	else
	{
		AddIssue(path, "is not finite, which a file cannot hold");
	}

	return pNode;
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteFloats(std::span<float const> const values, SPath const& path)
{
	SNode* pList{ nullptr };

	if (std::ranges::all_of(values, [](float const value) { return std::isfinite(value); }))
	{
		pList = &m_document.MakeNode(EKind::List);

		for (float const value : values)
		{
			AppendChild(*pList, m_document.MakeNumber(value));
		}
	}
	else
	{
		AddIssue(path, "is not finite, which a file cannot hold");
	}

	return pList;
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteRaw(std::string const& text, SPath const& path)
{
	SNode* pNode{ nullptr };

	if (!text.empty())
	{
		std::expected<SNode*, Json::SParseError> const parsed{ m_document.Parse(text) };

		if (!parsed.has_value())
		{
			AddIssue(path, "is no JSON");
		}
		else if ((m_depth + GetDepth(**parsed)) > Json::CDocument::MaxDepth)
		{
			AddIssue(path, "is nested deeper than a file is read");
		}
		else
		{
			pNode = *parsed;
		}
	}

	return pNode;
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteText(std::string const& text, SPath const& path)
{
	if (!Json::IsUtf8(text))
	{
		m_issues.emplace_back(0u, ToText(path), "is not UTF-8; what is not is written as a replacement character");
	}

	return &m_document.MakeText(text);
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteEnum(STypeInfo const& type, void const* const pValue, SPath const& path)
{
	int64_t const number{ type.pEnum->getNumber(pValue) };
	auto const    found{ std::ranges::find(type.pEnum->values, number, &Reflection::SEnumValue::number) };
	SNode*        pNode{ nullptr };

	if (found != type.pEnum->values.end())
	{
		pNode = &m_document.MakeText(found->name);
	}
	else
	{
		AddIssue(path, std::format("is {}, which is no {}", number, type.name));
	}

	return pNode;
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteList(STypeInfo const& type, void const* const pValue, SPath const& path)
{
	SNode&           list{ m_document.MakeNode(EKind::List) };
	STypeInfo const& element{ type.pList->getElementType() };
	size_t const     size{ type.pList->getSize(pValue) };

	for (size_t index{ 0u }; index < size; ++index)
	{
		SPath const  elementPath{ &path, {}, index };
		SNode* const pNode{ WriteValue(element, type.pList->getElement(pValue, index), Reflection::GetDefault(element), elementPath) };

		if (pNode != nullptr)
		{
			AppendChild(list, *pNode);
		}
	}

	return &list;
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteRow(STypeInfo const& type, void const* const pValue, void const* const pDefault, SPath const& path)
{
	SNode* pNode{ nullptr };

	if (type.isOneTaken && AreAllOfOneValue(type, pValue))
	{
		SFieldInfo const& first{ type.fields.front() };

		pNode = WriteValue(*first.pType, GetFieldValue(first, pValue), GetFieldValue(first, pDefault), path);
	}
	else
	{
		SNode& list{ m_document.MakeNode(EKind::List) };
		bool   isWhole{ true };

		for (SFieldInfo const& field : type.fields)
		{
			SNode* const pField{ WriteValue(*field.pType, GetFieldValue(field, pValue), GetFieldValue(field, pDefault), path) };

			isWhole = isWhole && (pField != nullptr);

			if (isWhole)
			{
				AppendChild(list, *pField);
			}
		}

		pNode = isWhole ? &list : nullptr;
	}

	return pNode;
}

//////////////////////////////////////////////////////////////////////////
SNode* CWriter::WriteStandIn(STypeInfo const& type, void const* const pValue, SPath const& path)
{
	STypeInfo const&         standIn{ *type.pStandIn->pType };
	Reflection::CValue const standInValue{ standIn };

	type.pStandIn->toStandIn(pValue, standInValue.Get());

	return WriteValue(standIn, standInValue.Get(), Reflection::GetDefault(standIn), path);
}

//////////////////////////////////////////////////////////////////////////
void CWriter::AddIssue(SPath const& path, std::string message)
{
	m_issues.emplace_back(0u, ToText(path), std::move(message) + "; it is left out");
}
} // namespace Tge::Serialization::Impl
