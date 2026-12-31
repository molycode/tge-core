#include <tge/serialization/text.hpp>

#include <tge/assert.hpp>
#include <tge/json/print.hpp>

#include <algorithm>
#include <cstdint>
#include <format>
#include <ranges>

namespace Tge::Serialization
{
namespace
{
constexpr std::string_view VersionKey{ "version" };

//////////////////////////////////////////////////////////////////////////
// The oldest version that the steps lead on from without a gap: read past one, a file would be taken as if nothing had changed there.
uint32_t GetOldestRead(SFormat const& format)
{
	uint32_t oldest{ format.version };

	for (SUpgrade const& upgrade : format.upgrades | std::views::reverse)
	{
		oldest = ((upgrade.from + 1u) == oldest) ? upgrade.from : oldest;
	}

	return oldest;
}

//////////////////////////////////////////////////////////////////////////
std::string Refuse(SFormat const& format, Json::SNode const* const pVersion, uint32_t const oldest)
{
	int64_t     version{ 0 };
	bool const  isStated{ (pVersion != nullptr) && Json::ToNumber(*pVersion, version) };
	std::string reason{ isStated ? std::format("is of {} version {}", format.noun, version) : std::format("states no {} version", format.noun) };

	reason += (oldest < format.version) ? std::format(" where {} to {} are read", oldest, format.version) : std::format(" where {} is read", format.version);

	if (isStated && (version < int64_t{ oldest }) && !format.advice.empty())
	{
		reason += std::format("; {}", format.advice);
	}

	return reason;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
std::expected<Json::SNode*, std::string> OpenText(Json::CDocument& document, std::string_view const text, SFormat const& format, std::vector<SIssue>& issues)
{
	std::expected<Json::SNode*, Json::SParseError> const parsed{ document.Parse(text) };
	std::expected<Json::SNode*, std::string>             opened{ nullptr };

	if (!parsed.has_value())
	{
		opened = std::unexpected{ std::format("is no JSON: line {}, column {}: {}", parsed.error().line, parsed.error().column, parsed.error().message) };
	}
	else if ((*parsed)->kind != Json::EKind::Object)
	{
		opened = std::unexpected{ std::string{ "is no JSON object" } };
	}
	else
	{
		Json::SNode&       root{ **parsed };
		Json::SNode* const pVersion{ FindChild(root, VersionKey) };
		uint32_t const     oldest{ GetOldestRead(format) };
		int64_t            version{ 0 };

		if ((pVersion != nullptr) && Json::ToNumber(*pVersion, version) && (version >= int64_t{ oldest }) && (version <= int64_t{ format.version }))
		{
			RemoveChild(root, *pVersion);

			for (SUpgrade const& upgrade : format.upgrades | std::views::filter([version](SUpgrade const& step) { return int64_t{ step.from } >= version; }))
			{
				upgrade.apply(document, root, issues);
			}

			opened = &root;
		}
		else
		{
			opened = std::unexpected{ Refuse(format, pVersion, oldest) };
		}
	}

	return opened;
}

//////////////////////////////////////////////////////////////////////////
std::string CloseText(Json::CDocument& document, Json::SNode& root, SFormat const& format)
{
	TGE_ASSERT(root.kind == Json::EKind::Object, "Only an object has a version");
	TGE_ASSERT(FindChild(root, VersionKey) == nullptr, "A field of the type has the name of the file's version");

	Json::SNode& version{ document.AddChild(root, VersionKey, document.MakeNumber(uint64_t{ format.version })) };

	// First where the children keep their order.
	if (root.pFirst != &version)
	{
		RemoveChild(root, version);
		version.pNext = root.pFirst;
		root.pFirst   = &version;
		++root.numChildren;
	}

	return Json::Print(root, format.layout);
}
} // namespace Tge::Serialization
