#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace Tge::Reflection
{
struct SEnumValue final
{
	std::string_view name{};
	int64_t          number{ 0 };
};

struct SEnumInfo final
{
	std::span<SEnumValue const> values{};
	int64_t                   (*getNumber)(void const* pValue){ nullptr };
	void                      (*setNumber)(void* pValue, int64_t number){ nullptr };
};
} // namespace Tge::Reflection
