#include <tge/serialization/describe_type.hpp>

#include <tge/json/document.hpp>
#include <tge/json/print.hpp>
#include <tge/serialization/write.hpp>

#include <string_view>

namespace Tge::Serialization
{
namespace
{
using Reflection::EKind;
using Reflection::SFieldInfo;
using Reflection::STypeInfo;

//////////////////////////////////////////////////////////////////////////
std::vector<SFieldSchema> DescribeFields(STypeInfo const& type, void const* const pDefault)
{
	std::vector<SFieldSchema> described{};

	for (SFieldInfo const& field : type.fields)
	{
		if (field.meta.isSaved)
		{
			void const* const pValue{ GetFieldValue(field, pDefault) };
			SFieldSchema&     schema{ described.emplace_back() };

			schema.name            = field.name;
			schema.kind            = field.pType->kind;
			schema.type            = field.pType->name;
			schema.unit            = field.meta.unit;
			schema.min             = static_cast<float>(field.meta.min);
			schema.max             = static_cast<float>(field.meta.max);
			schema.isMinOutside    = field.meta.isMinOutside;
			schema.isMaxOutside    = field.meta.isMaxOutside;
			schema.isInfiniteTaken = field.meta.isInfiniteTaken;
			schema.isColor         = field.meta.isColor;
			schema.isFileName      = field.meta.isFileName;
			schema.stated          = field.meta.stated;
			schema.formerly        = field.meta.formerly;
			schema.asset           = field.meta.asset;
			schema.note            = field.meta.note;

			if (field.pType->kind == EKind::Object)
			{
				schema.fields = DescribeFields(*field.pType, pValue);
			}
			else
			{
				Json::CDocument     document{};
				std::vector<SIssue> issues{};

				schema.defaultValue.text = Json::PrintLine(WriteValue(document, *field.pType, pValue, EScope::Changes, issues));
			}

			if (field.pType->kind == EKind::Enum)
			{
				for (Reflection::SEnumValue const& value : field.pType->pEnum->values)
				{
					schema.names.emplace_back(value.name);
				}
			}
		}
	}

	return described;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
STypeSchema DescribeType(STypeInfo const& type)
{
	return STypeSchema{ std::string{ type.name }, DescribeFields(type, GetDefault(type)) };
}
} // namespace Tge::Serialization
