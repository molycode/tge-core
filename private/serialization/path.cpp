#include "path.hpp"

#include <format>

namespace Tge::Serialization::Impl
{
//////////////////////////////////////////////////////////////////////////
std::string ToText(SPath const& path)
{
	std::string text{ (path.pParent != nullptr) ? ToText(*path.pParent) : std::string{} };

	if (!path.name.empty())
	{
		text += text.empty() ? "" : ".";
		text += path.name;
	}
	else if (path.pParent != nullptr)
	{
		text += std::format("[{}]", path.index);
	}

	return text;
}
} // namespace Tge::Serialization::Impl
