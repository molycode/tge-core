#include "nearest_name.hpp"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <vector>

namespace Tge::Serialization::Impl
{
namespace
{
constexpr size_t MostEdits{ 2u };

//////////////////////////////////////////////////////////////////////////
char ToLower(char const character)
{
	return ((character >= 'A') && (character <= 'Z')) ? static_cast<char>(character - 'A' + 'a') : character;
}

//////////////////////////////////////////////////////////////////////////
// Levenshtein's distance, without regard to case.
size_t CountEdits(std::string_view const left, std::string_view const right)
{
	std::vector<size_t> row(right.size() + 1u);
	std::iota(row.begin(), row.end(), size_t{ 0u });

	for (size_t at{ 0u }; at < left.size(); ++at)
	{
		size_t diagonal{ row[0] };

		row[0] = at + 1u;

		for (size_t other{ 0u }; other < right.size(); ++other)
		{
			size_t const replaced{ diagonal + ((ToLower(left[at]) == ToLower(right[other])) ? 0u : 1u) };

			diagonal        = row[other + 1u];
			row[other + 1u] = std::min({ replaced, row[other] + 1u, diagonal + 1u });
		}
	}

	return row.back();
}
} // namespace

//////////////////////////////////////////////////////////////////////////
std::string_view FindNearestName(Reflection::STypeInfo const& type, std::string_view const name)
{
	std::string_view nearest{};
	size_t           leastEdits{ std::min(MostEdits, name.size() / 3u) + 1u };

	for (Reflection::SFieldInfo const& field : type.fields)
	{
		size_t const numEdits{ field.meta.isSaved ? CountEdits(field.name, name) : leastEdits };

		nearest    = (numEdits < leastEdits) ? field.name : nearest;
		leastEdits = std::min(leastEdits, numEdits);
	}

	return nearest;
}
} // namespace Tge::Serialization::Impl
