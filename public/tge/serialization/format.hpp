#pragma once

#include <tge/serialization/upgrade.hpp>

#include <tge/json/layout.hpp>

#include <cstdint>
#include <span>
#include <string_view>

namespace Tge::Serialization
{
// A kind of file: what its texts have in common beside the type they hold.
struct SFormat final
{
	std::string_view          noun{};         // as a refusal calls it: "look"
	uint32_t                  version{ 1u };  // the one it is written in
	std::span<SUpgrade const> upgrades{};     // a step from each older version that is still read, the oldest first
	Json::SLayout             layout{};
	std::string_view          advice{};       // what to do with a file too old to be read, empty for nothing
};
} // namespace Tge::Serialization
