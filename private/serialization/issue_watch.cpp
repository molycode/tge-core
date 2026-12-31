#include <tge/serialization/issue_watch.hpp>
#include "issue_sink.hpp"

#include <tge/assert.hpp>

#include <algorithm>

namespace Tge::Serialization
{
thread_local std::vector<SIssue>* Impl::gIssueSink{ nullptr };

//////////////////////////////////////////////////////////////////////////
void CIssueWatch::Initialize()
{
	TGE_ASSERT(Impl::gIssueSink == nullptr, "Two watches of one thread's issues");

	Impl::gIssueSink = &m_issues;
}

//////////////////////////////////////////////////////////////////////////
void CIssueWatch::Terminate()
{
	Impl::gIssueSink = nullptr;
}

//////////////////////////////////////////////////////////////////////////
bool CIssueWatch::HasLoss() const
{
	return std::ranges::contains(m_issues, EIssueKind::Loss, &SIssue::kind);
}
} // namespace Tge::Serialization
