#pragma once

#include <tge/reflection/description.hpp>
#include <tge/reflection/field.hpp>
#include <tge/reflection/kind.hpp>
#include <tge/reflection/raw_value.hpp>
#include <tge/reflection/stated.hpp>

#include <array>
#include <limits>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace Tge::Serialization
{
// A field of a described type as a file says it, for a program that does not have the type: Reflection::SFieldMeta's words, with the names of an enum and the fields of an object.
struct SFieldSchema final
{
	std::string               name{};
	Reflection::EKind         kind{ Reflection::EKind::Raw };  // of a later build's kind too, whose name is none here
	std::string               type{};  // a described type's name: "guid"
	std::string               unit{};
	float                     min{ -std::numeric_limits<float>::infinity() };
	float                     max{ std::numeric_limits<float>::infinity() };
	bool                      isMinOutside{ false };
	bool                      isMaxOutside{ false };
	bool                      isInfiniteTaken{ false };
	bool                      isColor{ false };
	bool                      isFileName{ false };
	Reflection::EStated       stated{ Reflection::EStated::WhereChanged };
	std::string               formerly{};
	std::string               asset{};
	std::string               note{};
	Reflection::SRawValue     defaultValue{};  // none of an object, whose fields say theirs
	std::vector<std::string>  names{};
	std::vector<SFieldSchema> fields{};
};
} // namespace Tge::Serialization

template <>
struct Tge::Reflection::SDescription<Tge::Reflection::EKind> final
{
	static constexpr std::string_view name{ "kind" };
	static constexpr std::array       names{
		std::pair{ std::string_view{ "bool" }, EKind::Bool },
		std::pair{ std::string_view{ "uint8" }, EKind::UInt8 },
		std::pair{ std::string_view{ "int32" }, EKind::Int32 },
		std::pair{ std::string_view{ "uint32" }, EKind::UInt32 },
		std::pair{ std::string_view{ "float" }, EKind::Float },
		std::pair{ std::string_view{ "vec2" }, EKind::Vec2 },
		std::pair{ std::string_view{ "vec3" }, EKind::Vec3 },
		std::pair{ std::string_view{ "vec4" }, EKind::Vec4 },
		std::pair{ std::string_view{ "quaternion" }, EKind::Quat },
		std::pair{ std::string_view{ "text" }, EKind::Text },
		std::pair{ std::string_view{ "coded" }, EKind::Coded },
		std::pair{ std::string_view{ "raw" }, EKind::Raw },
		std::pair{ std::string_view{ "enum" }, EKind::Enum },
		std::pair{ std::string_view{ "optional" }, EKind::Optional },
		std::pair{ std::string_view{ "list" }, EKind::List },
		std::pair{ std::string_view{ "row" }, EKind::Row },
		std::pair{ std::string_view{ "object" }, EKind::Object },
		std::pair{ std::string_view{ "standIn" }, EKind::StandIn },
	};
};

template <>
struct Tge::Reflection::SDescription<Tge::Reflection::EStated> final
{
	static constexpr std::string_view name{ "when it is stated" };
	static constexpr std::array       names{
		std::pair{ std::string_view{ "whereChanged" }, EStated::WhereChanged },
		std::pair{ std::string_view{ "always" }, EStated::Always },
		std::pair{ std::string_view{ "required" }, EStated::Required },
	};
};

template <>
struct Tge::Reflection::SDescription<Tge::Serialization::SFieldSchema> final
{
	static constexpr std::string_view name{ "field" };
	static constexpr std::tuple       fields{
		SField{ "name", &Serialization::SFieldSchema::name, { .stated = EStated::Required } },
		SField{ "kind", &Serialization::SFieldSchema::kind, { .stated = EStated::Always } },
		SField{ "type", &Serialization::SFieldSchema::type },
		SField{ "unit", &Serialization::SFieldSchema::unit },
		SField{ "min", &Serialization::SFieldSchema::min, { .isInfiniteTaken = true } },
		SField{ "max", &Serialization::SFieldSchema::max, { .isInfiniteTaken = true } },
		SField{ "isMinOutside", &Serialization::SFieldSchema::isMinOutside },
		SField{ "isMaxOutside", &Serialization::SFieldSchema::isMaxOutside },
		SField{ "isInfiniteTaken", &Serialization::SFieldSchema::isInfiniteTaken },
		SField{ "isColor", &Serialization::SFieldSchema::isColor },
		SField{ "isFileName", &Serialization::SFieldSchema::isFileName },
		SField{ "stated", &Serialization::SFieldSchema::stated },
		SField{ "formerly", &Serialization::SFieldSchema::formerly },
		SField{ "asset", &Serialization::SFieldSchema::asset },
		SField{ "note", &Serialization::SFieldSchema::note },
		SField{ "default", &Serialization::SFieldSchema::defaultValue },
		SField{ "names", &Serialization::SFieldSchema::names },
		SField{ "fields", &Serialization::SFieldSchema::fields },
	};
};
