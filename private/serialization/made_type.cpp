#include <tge/serialization/made_type.hpp>

#include <tge/serialization/read.hpp>

#include <tge/assert.hpp>
#include <tge/guid.hpp>
#include <tge/json/document.hpp>
#include <tge/reflection/are_names_apart.hpp>
#include <tge/reflection/describe_guid.hpp>
#include <tge/reflection/find_fault.hpp>
#include <tge/reflection/get_type_info.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

namespace Tge::Serialization
{
namespace
{
using Reflection::CValue;
using Reflection::EKind;
using Reflection::SFieldInfo;
using Reflection::STypeInfo;

struct SAnyGuidTag;

// Of blocks in one another that a name stands for: a file is not read deeper than CDocument::MaxDepth.
constexpr ptrdiff_t MostBlocks{ 8 };

// A value of a made type: one of each field's, by its place.
struct SMadeValue final
{
	std::vector<CValue> fields{};
};

//////////////////////////////////////////////////////////////////////////
void const* GetMadeField(SFieldInfo const& field, void const* const pOwner)
{
	return static_cast<SMadeValue const*>(pOwner)->fields[field.index].Get();
}

//////////////////////////////////////////////////////////////////////////
bool IsName(std::string_view const name)
{
	return !name.empty() && !name.starts_with('.') && !name.ends_with('.') && !name.contains("..") && (std::ranges::count(name, '.') <= MostBlocks);
}

//////////////////////////////////////////////////////////////////////////
// Of every field its kind's own default.
void* MakeEmptyValue(STypeInfo const& type)
{
	SMadeValue* const pMade{ new SMadeValue{} };

	pMade->fields.reserve(type.fields.size());

	for (SFieldInfo const& field : type.fields)
	{
		pMade->fields.emplace_back(*field.pType);
	}

	return pMade;
}

//////////////////////////////////////////////////////////////////////////
void DestroyValue(void* const pValue)
{
	delete static_cast<SMadeValue*>(pValue);
}
} // namespace

//////////////////////////////////////////////////////////////////////////
void CMadeType::Initialize(STypeSchema schema, std::vector<SIssue>& issues)
{
	TGE_ASSERT(m_default == nullptr, "A type is made once: whoever holds its information keeps it");

	m_schema = std::move(schema);
	DropFieldsWithoutNames(issues);
	m_fields.reserve(m_schema.fields.size());

	for (SFieldSchema const& field : m_schema.fields)
	{
		Reflection::SFieldMeta const meta{
			.unit            = field.unit,
			.min             = field.min,
			.max             = field.max,
			.isMinOutside    = field.isMinOutside,
			.isMaxOutside    = field.isMaxOutside,
			.isInfiniteTaken = field.isInfiniteTaken,
			.isColor         = field.isColor,
			.isFileName      = field.isFileName,
			.stated          = field.stated,
			.formerly        = field.formerly,
			.asset           = field.asset,
			.note            = field.note
		};

		m_fields.emplace_back(field.name, &MakeFieldType(field, issues), &GetMadeField, meta, m_fields.size());
	}

	m_info.name    = m_schema.name;
	m_info.size    = sizeof(SMadeValue);
	m_info.fields  = m_fields;
	m_info.pMaker  = this;
	m_info.create  = &MakeEmptyValue;
	m_info.destroy = &DestroyValue;
	m_default      = std::make_unique<CValue>(m_info);

	for (size_t index{ 0u }; index < m_fields.size(); ++index)
	{
		ReadDefault(index, issues);
	}

	// From here on a value begins with these.
	m_info.getDefault = [](STypeInfo const& type) -> void const* { return static_cast<CMadeType const*>(type.pMaker)->m_default->Get(); };
	m_info.create     = [](STypeInfo const& type) -> void*
	{
		return new SMadeValue{ *static_cast<SMadeValue const*>(static_cast<CMadeType const*>(type.pMaker)->m_default->Get()) };
	};
}

//////////////////////////////////////////////////////////////////////////
// What the compiler holds a compiled type to.
void CMadeType::DropFieldsWithoutNames(std::vector<SIssue>& issues)
{
	std::vector<SFieldSchema> kept{};
	std::vector<SFieldInfo>   names{};

	// The names are views into these.
	kept.reserve(m_schema.fields.size());

	for (SFieldSchema& field : m_schema.fields)
	{
		SFieldInfo const named{ .name = field.name, .meta = { .formerly = field.formerly } };

		if (IsName(field.name) && std::ranges::all_of(names, [&named](SFieldInfo const& other) { return AreNamesApart(other, named); }))
		{
			SFieldSchema const& own{ kept.emplace_back(std::move(field)) };

			names.emplace_back(SFieldInfo{ .name = own.name, .meta = { .formerly = own.formerly } });
		}
		else
		{
			issues.emplace_back(0u, std::format("{}.{}", m_schema.name, field.name), "has no name that it can have beside the other fields; it is left out");
		}
	}

	m_schema.fields = std::move(kept);
}

//////////////////////////////////////////////////////////////////////////
void CMadeType::ReadDefault(size_t const index, std::vector<SIssue>& issues)
{
	SFieldInfo const&  field{ m_fields[index] };
	std::string const& text{ m_schema.fields[index].defaultValue.text };
	void* const        pValue{ GetFieldValue(field, m_default->Get()) };
	bool               isRead{ true };

	if (!text.empty() && (field.pType->kind != EKind::Object))
	{
		Json::CDocument                                      document{};
		std::expected<Json::SNode*, Json::SParseError> const parsed{ document.Parse(text) };

		if (parsed.has_value() && ((*parsed)->kind == Json::EKind::Null) && field.meta.isInfiniteTaken && (field.pType->kind == EKind::Float))
		{
			*static_cast<float*>(pValue) = std::numeric_limits<float>::infinity();
		}
		else
		{
			std::vector<SIssue> issuesOfIt{};

			isRead = parsed.has_value() && ReadValue(**parsed, *field.pType, pValue, issuesOfIt) && issuesOfIt.empty();
		}
	}

	std::optional<Reflection::SFault> const fault{ FindRangeFault(field, pValue) };

	if (!isRead || fault.has_value())
	{
		issues.emplace_back(0u, std::format("{}.{}", m_schema.name, field.name), "has a default that is no value of it");
	}
}

//////////////////////////////////////////////////////////////////////////
STypeInfo const& CMadeType::MakeEnum(SFieldSchema const& field)
{
	SMadeEnum& made{ *m_enums.emplace_back(std::make_unique<SMadeEnum>()) };

	for (std::string const& name : field.names)
	{
		made.values.emplace_back(name, static_cast<int64_t>(made.values.size()));
	}

	made.names.values    = made.values;
	made.names.getNumber = [](void const* const pValue) { return *static_cast<int64_t const*>(pValue); };
	made.names.setNumber = [](void* const pValue, int64_t const number) { *static_cast<int64_t*>(pValue) = number; };
	made.info.name       = field.type;
	made.info.kind       = EKind::Enum;
	made.info.size       = sizeof(int64_t);
	made.info.pEnum      = &made.names;
	made.info.getDefault = [](STypeInfo const&) -> void const*
	{
		static int64_t const First{ 0 };

		return &First;
	};
	made.info.create     = [](STypeInfo const&) -> void* { return new int64_t{ 0 }; };
	made.info.destroy    = [](void* const pValue) { delete static_cast<int64_t*>(pValue); };

	return made.info;
}

//////////////////////////////////////////////////////////////////////////
STypeInfo const& CMadeType::MakeFieldType(SFieldSchema const& field, std::vector<SIssue>& issues)
{
	STypeInfo const* pType{ &Reflection::GetTypeInfo<Reflection::SRawValue>() };

	switch (field.kind)
	{
		case EKind::Bool:
		{
			pType = &Reflection::GetTypeInfo<bool>();
			break;
		}
		case EKind::UInt8:
		{
			pType = &Reflection::GetTypeInfo<uint8_t>();
			break;
		}
		case EKind::Int32:
		{
			pType = &Reflection::GetTypeInfo<int32_t>();
			break;
		}
		case EKind::UInt32:
		{
			pType = &Reflection::GetTypeInfo<uint32_t>();
			break;
		}
		case EKind::Float:
		{
			pType = &Reflection::GetTypeInfo<float>();
			break;
		}
		case EKind::Vec2:
		{
			pType = &Reflection::GetTypeInfo<Math::Vec2>();
			break;
		}
		case EKind::Vec3:
		{
			pType = &Reflection::GetTypeInfo<Math::Vec3>();
			break;
		}
		case EKind::Vec4:
		{
			pType = &Reflection::GetTypeInfo<Math::Vec4>();
			break;
		}
		case EKind::Quat:
		{
			pType = &Reflection::GetTypeInfo<Math::Quat>();
			break;
		}
		case EKind::Text:
		{
			pType = &Reflection::GetTypeInfo<std::string>();
			break;
		}
		case EKind::Coded:
		{
			STypeInfo const& guid{ Reflection::GetTypeInfo<SGuid<SAnyGuidTag>>() };

			pType = (field.type == guid.name) ? &guid : pType;
			break;
		}
		case EKind::Enum:
		{
			// Without a name there is none that a value could have.
			if (!field.names.empty())
			{
				pType = &MakeEnum(field);
			}

			break;
		}
		case EKind::Object:
		{
			CMadeType& made{ *m_objects.emplace_back(std::make_unique<CMadeType>()) };

			made.Initialize(STypeSchema{ field.type, field.fields }, issues);
			pType = &made.GetInfo();
			break;
		}
		case EKind::Raw:
		case EKind::Optional:
		case EKind::List:
		case EKind::Row:
		case EKind::StandIn:
		{
			break;
		}
	}

	return *pType;
}
} // namespace Tge::Serialization
