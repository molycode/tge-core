#pragma once

#include <cstdint>

namespace Tge::Reflection
{
// What a value is, which says what of its type's information is there.
enum class EKind : uint8_t
{
	Bool,
	UInt8,
	Int32,
	UInt32,
	Float,
	Vec2,
	Vec3,
	Vec4,
	Quat,
	Text,
	Coded,     // written as a text: a GUID
	Raw,       // whatever is there, kept as it is (SRawValue)
	Enum,
	Optional,
	List,
	Row,       // fields known by their place: a curve's key
	Object,
	StandIn    // a type that keeps its members to itself, read and written as another
};
} // namespace Tge::Reflection
