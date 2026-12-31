#include "parser.hpp"

#include <tge/json/document.hpp>
#include <tge/json/utf8.hpp>

#include <string>

namespace Tge::Json::Impl
{
namespace
{
//////////////////////////////////////////////////////////////////////////
bool IsDigit(char const character)
{
	return (character >= '0') && (character <= '9');
}

//////////////////////////////////////////////////////////////////////////
bool IsHighSurrogate(uint32_t const unit)
{
	return (unit >= 0xD800u) && (unit <= 0xDBFFu);
}

//////////////////////////////////////////////////////////////////////////
bool IsLowSurrogate(uint32_t const unit)
{
	return (unit >= 0xDC00u) && (unit <= 0xDFFFu);
}

//////////////////////////////////////////////////////////////////////////
void WriteUtf8(uint32_t const codePoint, char*& pOut)
{
	if (codePoint < 0x80u)
	{
		*pOut++ = static_cast<char>(codePoint);
	}
	else if (codePoint < 0x800u)
	{
		*pOut++ = static_cast<char>(0xC0u | (codePoint >> 6u));
		*pOut++ = static_cast<char>(0x80u | (codePoint & 0x3Fu));
	}
	else if (codePoint < 0x10000u)
	{
		*pOut++ = static_cast<char>(0xE0u | (codePoint >> 12u));
		*pOut++ = static_cast<char>(0x80u | ((codePoint >> 6u) & 0x3Fu));
		*pOut++ = static_cast<char>(0x80u | (codePoint & 0x3Fu));
	}
	else
	{
		*pOut++ = static_cast<char>(0xF0u | (codePoint >> 18u));
		*pOut++ = static_cast<char>(0x80u | ((codePoint >> 12u) & 0x3Fu));
		*pOut++ = static_cast<char>(0x80u | ((codePoint >> 6u) & 0x3Fu));
		*pOut++ = static_cast<char>(0x80u | (codePoint & 0x3Fu));
	}
}
} // namespace

//////////////////////////////////////////////////////////////////////////
SNode* CParser::Parse()
{
	std::string_view const mark{ "\xEF\xBB\xBF" };

	if (std::string_view{ m_pAt, m_pEnd }.starts_with(mark))
	{
		m_pAt += mark.size();
	}

	SkipSpace();
	SNode* pRoot{ ParseValue(0u) };
	SkipSpace();

	if ((pRoot != nullptr) && (m_pAt != m_pEnd))
	{
		Fail("expected the end of the text");
		pRoot = nullptr;
	}

	return pRoot;
}

//////////////////////////////////////////////////////////////////////////
SNode* CParser::ParseValue(uint32_t const depth)
{
	SNode*     pNode{ nullptr };
	char const first{ (m_pAt != m_pEnd) ? *m_pAt : '\0' };

	if (depth > CDocument::MaxDepth)
	{
		Fail("nested too deep");
	}
	else if (first == '{')
	{
		pNode = ParseChildren(EKind::Object, '}', depth);
	}
	else if (first == '[')
	{
		pNode = ParseChildren(EKind::List, ']', depth);
	}
	else if (first == '"')
	{
		pNode = ParseText();
	}
	else if ((first == '-') || IsDigit(first))
	{
		pNode = ParseNumber();
	}
	else if (first == 't')
	{
		pNode = ParseWord("true", EKind::Bool, true);
	}
	else if (first == 'f')
	{
		pNode = ParseWord("false", EKind::Bool, false);
	}
	else if (first == 'n')
	{
		pNode = ParseWord("null", EKind::Null, false);
	}
	else
	{
		Fail("expected a value");
	}

	return pNode;
}

//////////////////////////////////////////////////////////////////////////
SNode* CParser::ParseChildren(EKind const kind, char const end, uint32_t const depth)
{
	SNode* const pParent{ MakeNode(kind) };
	bool const   isObject{ kind == EKind::Object };

	++m_pAt;
	SkipSpace();

	bool isOpen{ !Take(end) };

	while (isOpen && !m_hasFailed)
	{
		std::string_view key{};
		SNode* const     pChild{ (!isObject || ParseKey(key)) ? ParseValue(depth + 1u) : nullptr };

		if (pChild != nullptr)
		{
			pChild->key = key;
			AppendChild(*pParent, *pChild);
			SkipSpace();

			if (Take(','))
			{
				SkipSpace();
			}
			else if (Take(end))
			{
				isOpen = false;
			}
			else
			{
				Fail(isObject ? "expected ',' or '}'" : "expected ',' or ']'");
			}
		}
	}

	return m_hasFailed ? nullptr : pParent;
}

//////////////////////////////////////////////////////////////////////////
bool CParser::ParseKey(std::string_view& outKey)
{
	bool isRead{ false };

	if (!IsAt('"'))
	{
		Fail("expected a key in quotes");
	}
	else if (ReadText(outKey))
	{
		SkipSpace();
		isRead = Take(':');

		if (isRead)
		{
			SkipSpace();
		}
		else
		{
			Fail("expected ':'");
		}
	}

	return isRead;
}

//////////////////////////////////////////////////////////////////////////
SNode* CParser::ParseText()
{
	SNode* const pNode{ MakeNode(EKind::Text) };

	return ReadText(pNode->text) ? pNode : nullptr;
}

//////////////////////////////////////////////////////////////////////////
SNode* CParser::ParseNumber()
{
	SNode* const      pNode{ MakeNode(EKind::Number) };
	char const* const pStart{ m_pAt };

	Take('-');

	bool isNumber{ Take('0') || SkipDigits() };

	if (isNumber && Take('.'))
	{
		isNumber = SkipDigits();
	}

	if (isNumber && (IsAt('e') || IsAt('E')))
	{
		++m_pAt;

		if (!Take('+'))
		{
			Take('-');
		}

		isNumber = SkipDigits();
	}

	pNode->text = std::string_view{ pStart, m_pAt };

	if (!isNumber)
	{
		Fail("expected a digit");
	}

	return isNumber ? pNode : nullptr;
}

//////////////////////////////////////////////////////////////////////////
SNode* CParser::ParseWord(std::string_view const word, EKind const kind, bool const isTrue)
{
	SNode* pNode{ nullptr };

	if (std::string_view{ m_pAt, m_pEnd }.starts_with(word))
	{
		pNode         = MakeNode(kind);
		pNode->isTrue = isTrue;
		m_pAt += word.size();
	}
	else
	{
		Fail("expected a value");
	}

	return pNode;
}

//////////////////////////////////////////////////////////////////////////
// A view of the text itself but where it holds an escape: unescaped it is never longer, so it takes the room of what is left up to its quote.
bool CParser::ReadText(std::string_view& outText)
{
	char const* const pStart{ ++m_pAt };
	char*             pOut{ nullptr };
	char*             pOutStart{ nullptr };
	bool              isOpen{ true };

	while (isOpen && !m_hasFailed)
	{
		if (m_pAt == m_pEnd)
		{
			Fail("a text without its closing quote");
		}
		else if (*m_pAt == '"')
		{
			isOpen = false;
		}
		else if (*m_pAt == '\\')
		{
			if (pOut == nullptr)
			{
				std::string_view const rest{ pStart, m_pEnd };
				size_t                 quoteAt{ rest.find('"') };

				while ((quoteAt != std::string_view::npos) && (rest[quoteAt - 1u] == '\\'))
				{
					quoteAt = rest.find('"', quoteAt + 1u);
				}

				std::string_view const kept{ m_document.Keep(rest.substr(0u, quoteAt)) };

				pOutStart = const_cast<char*>(kept.data());
				pOut      = pOutStart + (m_pAt - pStart);
			}

			ReadEscape(pOut);
		}
		else if (static_cast<uint8_t>(*m_pAt) < 0x20u)
		{
			Fail("a control character in a text, which has to be escaped");
		}
		else
		{
			size_t const length{ (static_cast<uint8_t>(*m_pAt) < 0x80u) ? size_t{ 1u } : GetCharacterLength(std::string_view{ m_pAt, m_pEnd }) };

			if (length == 0u)
			{
				Fail("a text that is not UTF-8");
			}

			for (size_t index{ 0u }; index < length; ++index, ++m_pAt)
			{
				if (pOut != nullptr)
				{
					*pOut++ = *m_pAt;
				}
			}
		}
	}

	if (!m_hasFailed)
	{
		outText = (pOut != nullptr) ? std::string_view{ pOutStart, pOut } : std::string_view{ pStart, m_pAt };
		++m_pAt;
	}

	return !m_hasFailed;
}

//////////////////////////////////////////////////////////////////////////
bool CParser::ReadEscape(char*& pOut)
{
	constexpr std::string_view Escapes{ "\"\\/bfnrt" };
	constexpr std::string_view Characters{ "\"\\/\b\f\n\r\t" };

	++m_pAt;

	size_t const named{ (m_pAt != m_pEnd) ? Escapes.find(*m_pAt) : std::string_view::npos };

	if (named != std::string_view::npos)
	{
		*pOut++ = Characters[named];
		++m_pAt;
	}
	else if (Take('u'))
	{
		uint32_t high{ 0u };
		uint32_t low{ 0u };

		if (ReadCodeUnit(high))
		{
			if (!IsHighSurrogate(high) && !IsLowSurrogate(high))
			{
				WriteUtf8(high, pOut);
			}
			else if (IsHighSurrogate(high) && Take('\\') && Take('u') && ReadCodeUnit(low) && IsLowSurrogate(low))
			{
				WriteUtf8(0x10000u + ((high - 0xD800u) << 10u) + (low - 0xDC00u), pOut);
			}
			else
			{
				Fail("half a character: a surrogate without its other half");
			}
		}
	}
	else
	{
		Fail("an escape that JSON does not have");
	}

	return !m_hasFailed;
}

//////////////////////////////////////////////////////////////////////////
bool CParser::ReadCodeUnit(uint32_t& outUnit)
{
	uint32_t unit{ 0u };

	for (uint32_t digit{ 0u }; (digit < 4u) && !m_hasFailed; ++digit)
	{
		constexpr std::string_view Digits{ "0123456789abcdefABCDEF" };

		size_t const value{ (m_pAt != m_pEnd) ? Digits.find(*m_pAt) : std::string_view::npos };

		if (value != std::string_view::npos)
		{
			unit = (unit << 4u) | static_cast<uint32_t>((value < 16u) ? value : (value - 6u));
			++m_pAt;
		}
		else
		{
			Fail("expected four hexadecimal digits");
		}
	}

	outUnit = unit;

	return !m_hasFailed;
}

//////////////////////////////////////////////////////////////////////////
bool CParser::SkipDigits()
{
	char const* const pStart{ m_pAt };

	while ((m_pAt != m_pEnd) && IsDigit(*m_pAt))
	{
		++m_pAt;
	}

	return m_pAt != pStart;
}

//////////////////////////////////////////////////////////////////////////
void CParser::SkipSpace()
{
	while ((m_pAt != m_pEnd) && ((*m_pAt == ' ') || (*m_pAt == '\t') || (*m_pAt == '\n') || (*m_pAt == '\r')))
	{
		if (*m_pAt == '\n')
		{
			++m_line;
			m_pLine = m_pAt + 1;
		}

		++m_pAt;
	}
}

//////////////////////////////////////////////////////////////////////////
bool CParser::Take(char const character)
{
	bool const isTaken{ IsAt(character) };

	m_pAt += isTaken ? 1 : 0;

	return isTaken;
}

//////////////////////////////////////////////////////////////////////////
SNode* CParser::MakeNode(EKind const kind)
{
	SNode& node{ m_document.MakeNode(kind) };

	node.line = m_line;

	return &node;
}

//////////////////////////////////////////////////////////////////////////
void CParser::Fail(std::string_view const message)
{
	if (!m_hasFailed)
	{
		m_error     = SParseError{ m_line, static_cast<uint32_t>(m_pAt - m_pLine) + 1u, std::string{ message } };
		m_hasFailed = true;
	}
}
} // namespace Tge::Json::Impl
