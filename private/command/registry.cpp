#include "registry.hpp"

#include "group.hpp"

#include <tge/logging/loggers.hpp>
#include <tge/memory/tracking.hpp>
#include <algorithm>
#include <format>
#include <string>

namespace Tge::Command
{
namespace
{
Memory::CategoryId const GroupCategory{ Memory::RegisterCategory("Command") };

std::vector<std::string> Tokenize(std::string_view commandLine)
{
	std::vector<std::string> tokens;
	std::string token;

	for (char const character : commandLine)
	{
		if (character == ' ' || character == '\t')
		{
			if (!token.empty())
			{
				tokens.emplace_back(std::move(token));
				token.clear();
			}
		}
		else
		{
			token += character;
		}
	}

	if (!token.empty())
	{
		tokens.emplace_back(std::move(token));
	}

	return tokens;
}

CRegistry gRegistryImpl;
} // namespace

extern IRegistry* const gRegistry = static_cast<IRegistry*>(&gRegistryImpl);

//////////////////////////////////////////////////////////////////////////
IGroup* CRegistry::CreateGroup(std::string_view name, SColor const& color)
{
	Memory::TrackAllocation(GroupCategory, sizeof(CGroup));

	CGroup* pGroup{ new CGroup(name, color) };
	m_groups.emplace_back(pGroup);

	return pGroup;
}

//////////////////////////////////////////////////////////////////////////
void CRegistry::DestroyGroup(IGroup* pGroup)
{
	auto const it{ std::ranges::find(m_groups, pGroup) };

	if (it != m_groups.end())
	{
		Memory::TrackDeallocation(GroupCategory, sizeof(CGroup));

		// Every entry was created by CreateGroup, so the concrete type is known.
		delete static_cast<CGroup*>(*it);
		m_groups.erase(it);
	}
	else
	{
		gLog.Warning("Cannot destroy command group: it was not created by this registry");
	}
}

//////////////////////////////////////////////////////////////////////////
bool CRegistry::Execute(std::string_view commandLine)
{
	std::vector<std::string> const tokens{ Tokenize(commandLine) };
	bool executed{ false };

	if (!tokens.empty())
	{
		SCommand const* const pCommand{ Find(tokens[0]) };

		if (pCommand != nullptr)
		{
			pCommand->callback(tokens);
			executed = true;
		}
	}

	return executed;
}

//////////////////////////////////////////////////////////////////////////
std::string CRegistry::GetUsage(std::string_view name) const
{
	std::string const     verb{ name };
	SCommand const* const pCommand{ Find(verb) };
	std::string           usage;

	if (pCommand != nullptr)
	{
		for (std::string const& one : pCommand->usages)
		{
			usage += std::format("{}{} {}", usage.empty() ? "" : " | ", verb, one);
		}
	}

	return usage.empty() ? verb : usage;
}

//////////////////////////////////////////////////////////////////////////
SCommand const* CRegistry::Find(std::string const& name) const
{
	SCommand const* pFound{ nullptr };

	for (IGroup const* pGroup : m_groups)
	{
		if (pFound == nullptr)
		{
			auto const& commands{ pGroup->GetCommands() };
			auto const it{ commands.find(name) };

			if (it != commands.end())
			{
				pFound = &it->second;
			}
		}
	}

	return pFound;
}

//////////////////////////////////////////////////////////////////////////
void CRegistry::Terminate()
{
	if (!m_groups.empty())
	{
		gLog.Warning("{} command group(s) outlived the registry:", m_groups.size());

		for (IGroup const* pGroup : m_groups)
		{
			gLog.Warning("  - '{}'", pGroup->GetName());
		}
	}

	for (IGroup* pGroup : m_groups)
	{
		Memory::TrackDeallocation(GroupCategory, sizeof(CGroup));
		delete static_cast<CGroup*>(pGroup);
	}

	m_groups.clear();
}

namespace Internal
{
//////////////////////////////////////////////////////////////////////////
void Terminate()
{
	gRegistryImpl.Terminate();
}
} // namespace Internal
} // namespace Tge::Command
