#pragma once

#include <tge/serialization/issue.hpp>

#include <tge/non_copyable.hpp>

#include <span>
#include <vector>

namespace Tge::Serialization
{
// Has every issue that LogIssues is given on this thread from Initialize to Terminate. A module's reader logs what is wrong with a file and returns the value alone; this is for
// a tool that has to know it, as one that writes the file again. One at a time.
class CIssueWatch final : private SNoCopyNoMove
{
public:

	CIssueWatch() = default;
	~CIssueWatch() = default;

	void Initialize();
	void Terminate();

	std::span<SIssue const> GetIssues() const { return m_issues; }

	// Whether what was read, written over its file, would lose something of it.
	bool HasLoss() const;

private:

	std::vector<SIssue> m_issues{};
};
} // namespace Tge::Serialization
