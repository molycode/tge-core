#include <tge/reflection/find_field.hpp>

#include <algorithm>

namespace Tge::Reflection
{
//////////////////////////////////////////////////////////////////////////
SFieldInfo const* FindField(STypeInfo const& type, std::string_view const name)
{
	auto found{ std::ranges::find(type.fields, name, &SFieldInfo::name) };

	if (found == type.fields.end() && !name.empty())
	{
		found = std::ranges::find(type.fields, name, [](SFieldInfo const& field) { return field.meta.formerly; });
	}

	return (found != type.fields.end()) ? &*found : nullptr;
}
} // namespace Tge::Reflection
