#pragma once

#include <cstdint>

namespace Tge::Serialization
{
// What the file loses if what was read of it is written over it.
enum class EIssueKind : uint8_t
{
	Loss,        // something that somebody stated, and that is not in the value
	UnknownKey,  // a key that nobody reads, and that is no slip of one that is
	Note         // nothing
};
} // namespace Tge::Serialization
