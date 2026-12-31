#include "reader.hpp"
#include "messages.hpp"
#include "nearest_name.hpp"
#include "simple_values.hpp"

#include <tge/json/print.hpp>
#include <tge/reflection/assign.hpp>
#include <tge/reflection/find_fault.hpp>
#include <tge/reflection/find_field.hpp>
#include <tge/reflection/raw_value.hpp>
#include <tge/reflection/value.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <utility>

namespace Tge::Serialization::Impl
{
namespace
{
using Json::EKind;
using Json::SNode;
using Reflection::SFieldInfo;
using Reflection::STypeInfo;

// A file that is wrong throughout would else take many times its size to say so.
constexpr size_t MostIssues{ 1'000u };

//////////////////////////////////////////////////////////////////////////
std::string Join(std::string_view const prefix, std::string_view const key)
{
	std::string name{ prefix };
	name += key;

	return name;
}

//////////////////////////////////////////////////////////////////////////
// Whether it names an object that has some of the fields in it, or had.
bool IsBlock(STypeInfo const& type, std::string_view const name)
{
	auto const isWithin = [name](std::string_view const field) { return (field.size() > name.size()) && field.starts_with(name) && (field[name.size()] == '.'); };

	return std::ranges::any_of(type.fields, [&isWithin](SFieldInfo const& field) { return isWithin(field.name) || isWithin(field.meta.formerly); });
}
} // namespace

//////////////////////////////////////////////////////////////////////////
std::string CReader::ReadValue(SNode const& node, STypeInfo const& type, void* const pValue, void const* const pDefault, SPath const& path)
{
	std::string fault{};

	switch (type.kind)
	{
		case Reflection::EKind::Bool:
		case Reflection::EKind::UInt8:
		case Reflection::EKind::Int32:
		case Reflection::EKind::UInt32:
		case Reflection::EKind::Float:
		case Reflection::EKind::Vec2:
		case Reflection::EKind::Vec3:
		case Reflection::EKind::Vec4:
		case Reflection::EKind::Quat:
		case Reflection::EKind::Text:
		case Reflection::EKind::Coded:
		case Reflection::EKind::Enum:
		{
			fault = ReadSimpleValue(node, type, pValue);
			break;
		}
		case Reflection::EKind::Raw:
		{
			static_cast<Reflection::SRawValue*>(pValue)->text = Json::PrintLine(node);
			break;
		}
		case Reflection::EKind::Optional:
		{
			fault = ReadOptional(node, type, pValue, path);
			break;
		}
		case Reflection::EKind::List:
		{
			fault = ReadList(node, type, pValue, path);
			break;
		}
		case Reflection::EKind::Row:
		{
			fault = ReadRow(node, type, pValue, pDefault, path);
			break;
		}
		case Reflection::EKind::Object:
		{
			fault = ReadObject(node, type, pValue, pDefault, path);
			break;
		}
		case Reflection::EKind::StandIn:
		{
			fault = ReadStandIn(node, type, pValue, path);
			break;
		}
	}

	return fault;
}

//////////////////////////////////////////////////////////////////////////
void CReader::AddIssue(SNode const& node, SPath const& path, std::string message, EIssueKind const kind)
{
	if (m_issues.size() < MostIssues)
	{
		m_issues.emplace_back(node.line, ToText(path), std::move(message), kind);
	}
	else if (m_issues.size() == MostIssues)
	{
		m_issues.emplace_back(node.line, "", "there is more here and behind it that could not be taken as it stands", kind);
	}
	else if (kind == EIssueKind::Loss)
	{
		m_issues.back().kind = EIssueKind::Loss;
	}
}

//////////////////////////////////////////////////////////////////////////
std::string CReader::ReadOptional(SNode const& node, STypeInfo const& type, void* const pValue, SPath const& path)
{
	STypeInfo const& held{ *type.pOptional->pHeld };
	std::string      fault{};

	if (node.kind == EKind::Null)
	{
		type.pOptional->reset(pValue);
	}
	else if ((held.kind == Reflection::EKind::Text) && (node.kind == EKind::Text) && node.text.empty())
	{
		// Whoever has nothing to name leaves the key out.
		fault = "is empty";
	}
	else
	{
		fault = ReadValue(node, held, type.pOptional->emplace(pValue), Reflection::GetDefault(held), path);
	}

	return fault;
}

//////////////////////////////////////////////////////////////////////////
std::string CReader::ReadList(SNode const& node, STypeInfo const& type, void* const pValue, SPath const& path)
{
	bool const isList{ node.kind == EKind::List };

	if (isList)
	{
		STypeInfo const& element{ type.pList->getElementType() };
		size_t           index{ 0u };

		type.pList->clear(pValue);

		for (SNode const* pChild{ node.pFirst }; pChild != nullptr; pChild = pChild->pNext)
		{
			SPath const elementPath{ &path, {}, index };
			std::string fault{ ReadValue(*pChild, element, type.pList->append(pValue), Reflection::GetDefault(element), elementPath) };

			if (!fault.empty())
			{
				type.pList->removeLast(pValue);
				AddIssue(*pChild, elementPath, std::move(fault) + "; it is left out");
			}

			++index;
		}
	}

	return isList ? std::string{} : std::string{ "is no list" };
}

//////////////////////////////////////////////////////////////////////////
std::string CReader::ReadRow(SNode const& node, STypeInfo const& type, void* const pValue, void const* const pDefault, SPath const& path)
{
	bool const  isOne{ type.isOneTaken && (node.kind != EKind::List) };
	std::string fault{};

	if (!isOne && ((node.kind != EKind::List) || (node.numChildren != type.fields.size())))
	{
		fault = DescribeRow(type);
	}

	SNode const* pChild{ isOne ? &node : node.pFirst };

	for (SFieldInfo const& field : type.fields)
	{
		if (fault.empty())
		{
			void* const pField{ GetFieldValue(field, pValue) };

			fault  = ReadValue(*pChild, *field.pType, pField, GetFieldValue(field, pDefault), path);
			fault  = fault.empty() ? DescribeRangeFault(field, pField) : fault;
			fault  = (fault.empty() || isOne) ? fault : DescribeFaulty(field, fault);
			pChild = isOne ? pChild : pChild->pNext;
		}
	}

	return (fault.empty() && (type.getFault != nullptr)) ? std::string{ type.getFault(pValue) } : fault;
}

//////////////////////////////////////////////////////////////////////////
std::string CReader::ReadStandIn(SNode const& node, STypeInfo const& type, void* const pValue, SPath const& path)
{
	STypeInfo const&         standIn{ *type.pStandIn->pType };
	Reflection::CValue const standInValue{ standIn };
	std::string              fault{ ReadValue(node, standIn, standInValue.Get(), Reflection::GetDefault(standIn), path) };

	if (fault.empty() && !type.pStandIn->fromStandIn(standInValue.Get(), pValue))
	{
		fault = DescribeNone(type);
	}

	return fault;
}

//////////////////////////////////////////////////////////////////////////
std::string CReader::ReadObject(SNode const& node, STypeInfo const& type, void* const pValue, void const* const pDefault, SPath const& path)
{
	std::string fault{ (node.kind == EKind::Object) ? "" : "is no object" };

	if (fault.empty())
	{
		SOpenObject const object{ .node = node, .type = type, .pValue = pValue, .pDefault = pDefault, .path = path, .firstField = m_statedFields.size() };

		m_statedFields.resize(object.firstField + type.fields.size());
		FindFields(node, {}, object);

		for (size_t index{ 0u }; (index < type.fields.size()) && fault.empty(); ++index)
		{
			fault = ReadField(object, index);
		}

		fault = (fault.empty() && (type.getFault != nullptr)) ? Mend(object) : std::move(fault);
		m_statedFields.resize(object.firstField);
	}

	return fault;
}

//////////////////////////////////////////////////////////////////////////
void CReader::FindFields(SNode const& block, std::string_view const prefix, SOpenObject const& object)
{
	std::vector<SNode const*> blocks{};

	for (SNode const* pChild{ block.pFirst }; pChild != nullptr; pChild = pChild->pNext)
	{
		std::string            joined{};
		std::string_view const name{ prefix.empty() ? pChild->key : std::string_view{ joined = Join(prefix, pChild->key) } };
		SPath const            path{ &object.path, name };
		SFieldInfo const*      pField{ FindField(object.type, name) };
		bool const             isBlock{ IsBlock(object.type, name) };

		if (pChild->key.contains('.'))
		{
			AddIssue(*pChild, path, "is an unknown key, as what has a dot in its name stands in an object of its own; it is passed over");
		}
		else if (isBlock && (pChild->kind == EKind::Object))
		{
			// Of a value that became a block, a field in the block has the block's name as its former one.
			auto const same{ std::ranges::find(blocks, pChild->key, &SNode::key) };

			if (same != blocks.end())
			{
				AddIssue(**same, path, "is stated twice; the last one counts", EIssueKind::Note);
				*same = pChild;
			}
			else
			{
				blocks.emplace_back(pChild);
			}
		}
		else if ((pField != nullptr) && pField->meta.isSaved)
		{
			TakeField(*pChild, name, *pField, object);
		}
		else if (isBlock)
		{
			AddIssue(*pChild, path, "is no object; it is passed over");
		}
		else
		{
			AddIssue(*pChild, path, DescribeUnknown(object.type, name), FindNearestName(object.type, name).empty() ? EIssueKind::UnknownKey : EIssueKind::Loss);
		}
	}

	for (SNode const* const pBlock : blocks)
	{
		FindFields(*pBlock, Join(prefix, pBlock->key) + ".", object);
	}
}

//////////////////////////////////////////////////////////////////////////
void CReader::TakeField(SNode const& node, std::string_view const name, SFieldInfo const& field, SOpenObject const& object)
{
	size_t const       index{ static_cast<size_t>(&field - object.type.fields.data()) };
	SStatedField&      stated{ m_statedFields[object.firstField + index] };
	SStatedField const found{ &node, name != field.name };

	if (stated.pNode == nullptr)
	{
		stated = found;
	}
	else if (stated.isFormer == found.isFormer)
	{
		AddIssue(*stated.pNode, SPath{ &object.path, name }, "is stated twice; the last one counts", EIssueKind::Note);
		stated = found;
	}
	else
	{
		AddIssue(found.isFormer ? node : *stated.pNode, SPath{ &object.path, field.meta.formerly }, DescribeFormer(field), EIssueKind::Note);
		stated = found.isFormer ? stated : found;
	}
}

//////////////////////////////////////////////////////////////////////////
std::string CReader::ReadField(SOpenObject const& object, size_t const index)
{
	SFieldInfo const&  field{ object.type.fields[index] };
	SStatedField const stated{ m_statedFields[object.firstField + index] };
	bool const         isRequired{ field.meta.stated == Reflection::EStated::Required };
	std::string        fault{};

	if (stated.pNode != nullptr)
	{
		SNode const&      node{ *stated.pNode };
		SPath const       path{ &object.path, stated.isFormer ? field.meta.formerly : field.name };
		void* const       pField{ GetFieldValue(field, object.pValue) };
		void const* const pDefault{ GetFieldValue(field, object.pDefault) };

		if ((node.kind == EKind::Null) && field.meta.isInfiniteTaken && (field.pType->kind == Reflection::EKind::Float))
		{
			*static_cast<float*>(pField) = std::numeric_limits<float>::infinity();
		}
		else
		{
			fault = ReadValue(node, *field.pType, pField, pDefault, path);
		}

		if (fault.empty() && field.meta.isPlaceCounted && (field.pType->kind == Reflection::EKind::List)
		    && (field.pType->pList->getSize(pField) != node.numChildren))
		{
			fault = "has an entry that cannot be read, and the others are known by their number";
		}

		fault = fault.empty() ? DescribeRangeFault(field, pField) : fault;

		if (!fault.empty())
		{
			Assign(*field.pType, pField, pDefault);
		}

		if (!fault.empty() && !isRequired)
		{
			AddIssue(node, path, std::move(fault) + "; its default is taken");
			fault = {};
		}
	}

	if ((field.meta.stated == Reflection::EStated::Always) && (stated.pNode == nullptr))
	{
		AddIssue(object.node, SPath{ &object.path, field.name }, "is not stated; its default is taken", EIssueKind::Note);
	}

	if (isRequired && ((stated.pNode == nullptr) || !fault.empty()))
	{
		fault = fault.empty() ? DescribeMissing(field) : DescribeFaulty(field, fault);
	}

	return fault;
}

//////////////////////////////////////////////////////////////////////////
std::string CReader::Mend(SOpenObject const& object)
{
	std::string fault{ object.type.getFault(object.pValue) };

	for (size_t index{ 0u }; (index < object.type.fields.size()) && !fault.empty(); ++index)
	{
		SFieldInfo const&  field{ object.type.fields[index] };
		SNode const* const pNode{ m_statedFields[object.firstField + index].pNode };

		if ((pNode != nullptr) && (field.meta.stated != Reflection::EStated::Required))
		{
			void* const              pField{ GetFieldValue(field, object.pValue) };
			Reflection::CValue const aside{ *field.pType, pField };

			Assign(*field.pType, pField, GetFieldValue(field, object.pDefault));

			if (object.type.getFault(object.pValue).empty())
			{
				AddIssue(*pNode, SPath{ &object.path, field.name }, std::move(fault) + "; its default is taken");
				fault = {};
			}
			else
			{
				aside.CopyTo(pField);
			}
		}
	}

	return fault;
}
} // namespace Tge::Serialization::Impl
