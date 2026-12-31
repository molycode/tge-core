#pragma once

#include <tge/json/node.hpp>
#include <tge/json/parse_error.hpp>

#include <cstdint>
#include <string_view>

namespace Tge::Json
{
class CDocument;

namespace Impl
{
// Reads one text into a document's nodes. The first error ends it.
class CParser final
{
public:

	// `text` is the document's own copy, which the nodes view.
	CParser(CDocument& document, std::string_view text)
		: m_document{ document }
		, m_pBegin{ text.data() }
		, m_pEnd{ text.data() + text.size() }
	{
	}

	~CParser() = default;

	// None where the text is no JSON.
	SNode*             Parse();
	SParseError const& GetError() const { return m_error; }

private:

	SNode* ParseValue(uint32_t depth);
	SNode* ParseChildren(EKind kind, char end, uint32_t depth);
	bool   ParseKey(std::string_view& outKey);
	SNode* ParseText();
	SNode* ParseNumber();
	SNode* ParseWord(std::string_view word, EKind kind, bool isTrue);

	bool ReadText(std::string_view& outText);
	bool ReadEscape(char*& pOut);
	bool ReadCodeUnit(uint32_t& outUnit);
	bool SkipDigits();
	void SkipSpace();
	bool Take(char character);
	bool IsAt(char character) const { return (m_pAt != m_pEnd) && (*m_pAt == character); }

	SNode* MakeNode(EKind kind);
	void   Fail(std::string_view message);

	CDocument&  m_document;
	char const* m_pBegin{ nullptr };
	char const* m_pEnd{ nullptr };
	char const* m_pAt{ m_pBegin };
	char const* m_pLine{ m_pBegin };
	uint32_t    m_line{ 1u };
	bool        m_hasFailed{ false };
	SParseError m_error{};
};
} // namespace Impl
} // namespace Tge::Json
