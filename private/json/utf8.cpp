#include <tge/json/utf8.hpp>

#include <cstdint>

namespace Tge::Json
{
namespace
{
//////////////////////////////////////////////////////////////////////////
bool IsWithin(std::string_view const text, size_t const index, uint8_t const least, uint8_t const most)
{
	return (index < text.size()) && (static_cast<uint8_t>(text[index]) >= least) && (static_cast<uint8_t>(text[index]) <= most);
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// Table 3-7 of the Unicode standard, which leaves out overlong forms, surrogates and what is past U+10FFFF.
size_t GetCharacterLength(std::string_view const text)
{
	size_t        length{ 0u };
	uint8_t const lead{ text.empty() ? uint8_t{ 0xFFu } : static_cast<uint8_t>(text.front()) };

	if (lead < 0x80u)
	{
		length = 1u;
	}
	else if ((lead >= 0xC2u) && (lead <= 0xDFu))
	{
		length = IsWithin(text, 1u, 0x80u, 0xBFu) ? 2u : 0u;
	}
	else if ((lead >= 0xE0u) && (lead <= 0xEFu))
	{
		uint8_t const least{ (lead == 0xE0u) ? uint8_t{ 0xA0u } : uint8_t{ 0x80u } };
		uint8_t const most{ (lead == 0xEDu) ? uint8_t{ 0x9Fu } : uint8_t{ 0xBFu } };

		length = (IsWithin(text, 1u, least, most) && IsWithin(text, 2u, 0x80u, 0xBFu)) ? 3u : 0u;
	}
	else if ((lead >= 0xF0u) && (lead <= 0xF4u))
	{
		uint8_t const least{ (lead == 0xF0u) ? uint8_t{ 0x90u } : uint8_t{ 0x80u } };
		uint8_t const most{ (lead == 0xF4u) ? uint8_t{ 0x8Fu } : uint8_t{ 0xBFu } };

		length = (IsWithin(text, 1u, least, most) && IsWithin(text, 2u, 0x80u, 0xBFu) && IsWithin(text, 3u, 0x80u, 0xBFu)) ? 4u : 0u;
	}

	return length;
}

//////////////////////////////////////////////////////////////////////////
bool IsUtf8(std::string_view text)
{
	bool isValid{ true };

	while (isValid && !text.empty())
	{
		size_t const length{ GetCharacterLength(text) };

		isValid = (length > 0u);
		text.remove_prefix(length);
	}

	return isValid;
}
} // namespace Tge::Json
