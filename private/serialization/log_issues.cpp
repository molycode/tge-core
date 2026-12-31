#include <tge/serialization/log_issues.hpp>
#include "issue_sink.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <vector>

namespace Tge::Serialization
{
namespace
{
// Of one file. A file that is wrong throughout says so in as many lines as a person reads.
constexpr size_t MostKinds{ 16u };

struct SIssuesOfAKind final
{
	SIssue const* pFirst{ nullptr };
	size_t        numMore{ 0u };
};

//////////////////////////////////////////////////////////////////////////
// The last name in the path, without which entry of a list it is.
std::string_view GetKey(std::string_view const path)
{
	std::string_view const last{ path.substr(path.rfind('.') + 1u) };

	return last.substr(0u, last.find('['));
}
} // namespace

//////////////////////////////////////////////////////////////////////////
std::string Describe(SIssue const& issue)
{
	std::string description{ issue.path.empty() ? issue.message : std::format("{} {}", issue.path, issue.message) };

	// A key or a name with a line's end in it would write a line of its own into the log.
	std::ranges::replace_if(description, [](char const character) { return (static_cast<unsigned char>(character) < 0x20u) || (character == '\x7F'); }, '?');

	return description;
}

//////////////////////////////////////////////////////////////////////////
std::vector<std::string> Summarize(std::string_view const source, std::span<SIssue const> const issues)
{
	std::vector<SIssuesOfAKind> kinds{};
	size_t                      numUnnamed{ 0u };

	for (SIssue const& issue : issues)
	{
		auto const known{ std::ranges::find_if(kinds, [&issue](SIssuesOfAKind const& kind)
		                                       { return (kind.pFirst->message == issue.message) && (GetKey(kind.pFirst->path) == GetKey(issue.path)); }) };

		if (known != kinds.end())
		{
			++known->numMore;
		}
		else if (kinds.size() < MostKinds)
		{
			kinds.emplace_back(&issue);
		}
		else
		{
			++numUnnamed;
		}
	}

	std::vector<std::string> lines{};

	for (SIssuesOfAKind const& kind : kinds)
	{
		lines.emplace_back(std::format("{}{}: {}{}", source, (kind.pFirst->line > 0u) ? std::format(":{}", kind.pFirst->line) : std::string{},
		                               Describe(*kind.pFirst), (kind.numMore > 0u) ? std::format(" (and {} more like it)", kind.numMore) : std::string{}));
	}

	if (numUnnamed > 0u)
	{
		lines.emplace_back(std::format("{}: and {} more that could not be taken as they stand", source, numUnnamed));
	}

	return lines;
}

//////////////////////////////////////////////////////////////////////////
void LogIssues(Logging::CLog const& log, std::string_view const source, std::span<SIssue const> const issues)
{
	for (std::string const& line : Summarize(source, issues))
	{
		log.Warning("{}", line);
	}

	if (Impl::gIssueSink != nullptr)
	{
		Impl::gIssueSink->insert(Impl::gIssueSink->end(), issues.begin(), issues.end());
	}
}
} // namespace Tge::Serialization
