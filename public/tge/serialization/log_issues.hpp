#pragma once

#include <tge/serialization/issue.hpp>

#include <tge/logging/log.hpp>

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Tge::Serialization
{
// "models[3].position is not three numbers; its default is taken"
std::string Describe(SIssue const& issue);

// A line for each kind of issue, by the file's name, where the first one is and how many more there are of it: thousands of lights with one unknown key
// are one line.
std::vector<std::string> Summarize(std::string_view source, std::span<SIssue const> issues);

// Its lines as warnings.
void LogIssues(Logging::CLog const& log, std::string_view source, std::span<SIssue const> issues);
} // namespace Tge::Serialization
