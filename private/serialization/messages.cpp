#include "messages.hpp"
#include "nearest_name.hpp"

#include <tge/reflection/find_fault.hpp>

#include <format>
#include <optional>

namespace Tge::Serialization::Impl
{
using Reflection::SFieldInfo;
using Reflection::STypeInfo;

//////////////////////////////////////////////////////////////////////////
std::string DescribeRow(STypeInfo const& type)
{
	std::string description{ std::format("is no list of its {} values", type.fields.size()) };

	for (SFieldInfo const& field : type.fields)
	{
		description += std::format("{} {}", (&field == &type.fields.front()) ? ":" : ",", field.name);
	}

	return description;
}

//////////////////////////////////////////////////////////////////////////
std::string DescribeNone(STypeInfo const& type)
{
	return std::format("is no {}", type.name);
}

//////////////////////////////////////////////////////////////////////////
std::string DescribeMissing(SFieldInfo const& field)
{
	return std::format("has no '{}'", field.name);
}

//////////////////////////////////////////////////////////////////////////
std::string DescribeFaulty(SFieldInfo const& field, std::string_view const fault)
{
	return std::format("has a '{}' that {}", field.name, fault);
}

//////////////////////////////////////////////////////////////////////////
std::string DescribeFormer(SFieldInfo const& field)
{
	return std::format("is what '{}' was called, which is stated too; it is passed over", field.name);
}

//////////////////////////////////////////////////////////////////////////
std::string DescribeUnknown(STypeInfo const& type, std::string_view const name)
{
	std::string_view const nearest{ FindNearestName(type, name) };

	return std::format("is an unknown key{}; it is passed over", nearest.empty() ? std::string{} : std::format(", for '{}' perhaps", nearest));
}

//////////////////////////////////////////////////////////////////////////
std::string DescribeRangeFault(SFieldInfo const& field, void const* const pValue)
{
	std::optional<Reflection::SFault> const fault{ FindRangeFault(field, pValue) };
	std::string                             description{};

	if (fault.has_value())
	{
		description = fault->path.empty() ? fault->message : std::format("has a value, {}, that {}", fault->path, fault->message);
	}

	return description;
}
} // namespace Tge::Serialization::Impl
