#pragma once

#include <tge/serialization/format.hpp>
#include <tge/serialization/issue.hpp>
#include <tge/serialization/read.hpp>
#include <tge/serialization/scope.hpp>
#include <tge/serialization/write.hpp>

#include <tge/json/document.hpp>
#include <tge/reflection/type_info.hpp>

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace Tge::Serialization
{
// The root of a file's text, an object as the format's present version has it and without its version, or why the text is refused, as it follows
// the file's name: "is no JSON: line 3, column 7: expected ':'", "is of look version 9 where 1 to 2 are read".
std::expected<Json::SNode*, std::string> OpenText(Json::CDocument& document, std::string_view text, SFormat const& format, std::vector<SIssue>& issues);

// The object as a file's text, with the format's version.
std::string CloseText(Json::CDocument& document, Json::SNode& root, SFormat const& format);

//////////////////////////////////////////////////////////////////////////
// A file's text as its value, or why it is refused. What of it could not be taken as it stands is an issue, and the value has its default there.
template <typename T>
std::expected<T, std::string> ReadText(std::string_view const text, SFormat const& format, std::vector<SIssue>& issues)
{
	Json::CDocument                                document{};
	std::expected<Json::SNode*, std::string> const root{ OpenText(document, text, format, issues) };
	std::expected<T, std::string>                  read{ T{} };

	if (!root.has_value())
	{
		read = std::unexpected{ root.error() };
	}
	else if (size_t const numIssues{ issues.size() }; !Read(**root, *read, issues))
	{
		read = std::unexpected{ (issues.size() > numIssues) ? issues.back().message : std::string{} };
		issues.pop_back();
	}

	return read;
}

//////////////////////////////////////////////////////////////////////////
// A value as the one text a file of it has: what was read of that text is written as it again.
template <typename T>
std::string WriteText(T const& value, SFormat const& format, std::vector<SIssue>& issues, EScope const scope = EScope::Changes)
{
	Json::CDocument document{};

	return CloseText(document, Write(document, value, issues, scope), format);
}
} // namespace Tge::Serialization
