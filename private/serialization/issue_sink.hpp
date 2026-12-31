#pragma once

#include <tge/serialization/issue.hpp>

#include <vector>

namespace Tge::Serialization::Impl
{
// Where LogIssues puts a copy of what it is given, null for nowhere: CIssueWatch's.
extern thread_local std::vector<SIssue>* gIssueSink;
} // namespace Tge::Serialization::Impl
