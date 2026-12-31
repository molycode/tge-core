#pragma once

#include <tge/serialization/issue.hpp>
#include <tge/serialization/type_schema.hpp>

#include <tge/non_copyable.hpp>
#include <tge/reflection/enum_info.hpp>
#include <tge/reflection/field_info.hpp>
#include <tge/reflection/type_info.hpp>
#include <tge/reflection/value.hpp>

#include <memory>
#include <string>
#include <vector>

namespace Tge::Serialization
{
// A described type made of its schema, in a program that does not have it: read, written, compared, edited and shown as any other by its STypeInfo. What a schema cannot say how
// to make, a list, an optional, a row or a type of an unknown text form, is held as it is in the file (EKind::Raw), and so is a kind of field that this build does not know.
// It outlives its values and whoever keeps the address of its information.
class CMadeType final : private SNoCopyNoMove
{
public:

	CMadeType() = default;
	~CMadeType() = default;

	// Once. A field whose name a file could not hold beside the others' is left out with an issue, and a default that is no value of its field is the kind's own with one.
	void Initialize(STypeSchema schema, std::vector<SIssue>& issues);

	Reflection::STypeInfo const& GetInfo() const { return m_info; }

private:

	struct SMadeEnum final
	{
		std::vector<Reflection::SEnumValue> values{};
		Reflection::SEnumInfo               names{};
		Reflection::STypeInfo               info{};
	};

	void                         DropFieldsWithoutNames(std::vector<SIssue>& issues);
	void                         ReadDefault(size_t index, std::vector<SIssue>& issues);
	Reflection::STypeInfo const& MakeEnum(SFieldSchema const& field);
	Reflection::STypeInfo const& MakeFieldType(SFieldSchema const& field, std::vector<SIssue>& issues);

	STypeSchema                             m_schema{};  // whose names all that follows views
	std::vector<std::unique_ptr<SMadeEnum>> m_enums{};
	std::vector<std::unique_ptr<CMadeType>> m_objects{};
	std::vector<Reflection::SFieldInfo>     m_fields{};
	std::unique_ptr<Reflection::CValue>     m_default{};
	Reflection::STypeInfo                   m_info{};
};
} // namespace Tge::Serialization
