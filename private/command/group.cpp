#include "group.hpp"

#include <tge/logging/loggers.hpp>
#include <utility>

namespace Tge::Command
{
//////////////////////////////////////////////////////////////////////////
CGroup::CGroup(std::string_view name, SColor const& color)
	: m_name{ name }
	, m_color{ color }
{
}

//////////////////////////////////////////////////////////////////////////
void CGroup::RegisterCommand(std::string_view name, Callback callback)
{
	RegisterCommand(name, {}, {}, std::move(callback));
}

//////////////////////////////////////////////////////////////////////////
void CGroup::RegisterCommand(std::string_view name, std::string_view description, std::vector<std::string> usages, Callback callback)
{
	std::string verb{ name };

	if (m_commands.contains(verb))
	{
		gLog.Warning("'{}' is already registered in group '{}' and will be replaced", verb, m_name);
	}

	m_commands[std::move(verb)] = SCommand{ .callback    = std::move(callback),
	                                        .description = std::string{ description },
	                                        .usages      = std::move(usages) };
}
} // namespace Tge::Command
