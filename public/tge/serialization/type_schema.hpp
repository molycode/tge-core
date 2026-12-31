#pragma once

#include <tge/serialization/field_schema.hpp>

#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace Tge::Serialization
{
// A described type as a file says it.
struct STypeSchema final
{
	std::string               name{};
	std::vector<SFieldSchema> fields{};
};
} // namespace Tge::Serialization

template <>
struct Tge::Reflection::SDescription<Tge::Serialization::STypeSchema> final
{
	static constexpr std::string_view name{ "type" };
	static constexpr std::tuple       fields{
		SField{ "name", &Serialization::STypeSchema::name, { .stated = EStated::Required } },
		SField{ "fields", &Serialization::STypeSchema::fields },
	};
};
