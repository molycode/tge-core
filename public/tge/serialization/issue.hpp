#pragma once

#include <tge/serialization/issue_kind.hpp>

#include <cstdint>
#include <string>

namespace Tge::Serialization
{
// Something in a file that could not be taken as it stands, and what became of it.
struct SIssue final
{
	uint32_t    line{ 0u };  // counted from 1, and 0 where there is no text to point at
	std::string path{};      // of keys and indices: `models[3].position`; empty for the whole
	std::string message{};   // follows the path: "is not three numbers; its default is taken"
	EIssueKind  kind{ EIssueKind::Loss };
};
} // namespace Tge::Serialization
