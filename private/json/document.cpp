#include <tge/json/document.hpp>
#include "parser.hpp"

#include <tge/assert.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <system_error>
#include <type_traits>
#include <utility>

namespace Tge::Json
{
namespace
{
constexpr size_t LeastNodesInBlock{ 64u };
constexpr size_t MostNodesInBlock{ 8'192u };
constexpr size_t LeastCharactersInBlock{ 1'024u };

// A real number is written in plain digits from the first magnitude up to the second, and with an exponent outside them.
constexpr double LeastPlainMagnitude{ 1.0e-5 };
constexpr double LeastMagnitudeWithExponent{ 1.0e9 };

using TDigits = std::array<char, 64>;

//////////////////////////////////////////////////////////////////////////
template <typename T>
std::string_view WriteDigits(T const number, TDigits& digits)
{
	std::to_chars_result written{};

	if constexpr (std::is_floating_point_v<T>)
	{
		// -0 equals 0, and is written as it.
		T const    value{ (number == T{}) ? T{} : number };
		double const magnitude{ std::abs(static_cast<double>(value)) };
		bool const isPlain{ (magnitude == 0.0) || ((magnitude >= LeastPlainMagnitude) && (magnitude < LeastMagnitudeWithExponent)) };

		written = std::to_chars(digits.data(), digits.data() + digits.size(), value, isPlain ? std::chars_format::fixed : std::chars_format::scientific);
	}
	else
	{
		written = std::to_chars(digits.data(), digits.data() + digits.size(), number);
	}

	TGE_ASSERT(written.ec == std::errc{}, "A number's digits did not fit their buffer");

	return std::string_view{ digits.data(), written.ptr };
}

//////////////////////////////////////////////////////////////////////////
template <typename T>
SNode& MakeNumberNode(CDocument& document, T const number)
{
	TDigits digits{};
	SNode&  node{ document.MakeNode(EKind::Number) };

	node.text = document.Keep(WriteDigits(number, digits));

	return node;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
std::expected<SNode*, SParseError> CDocument::Parse(std::string_view const text)
{
	Impl::CParser parser{ *this, Keep(text) };
	SNode* const  pRoot{ parser.Parse() };

	return (pRoot != nullptr) ? std::expected<SNode*, SParseError>{ pRoot } : std::unexpected{ parser.GetError() };
}

//////////////////////////////////////////////////////////////////////////
SNode& CDocument::MakeNode(EKind const kind)
{
	if (m_numNodesTaken == m_numNodesInBlock)
	{
		m_numNodesInBlock = std::clamp(m_numNodesInBlock * 2u, LeastNodesInBlock, MostNodesInBlock);
		m_numNodesTaken   = 0u;
		m_nodeBlocks.emplace_back(std::make_unique<SNode[]>(m_numNodesInBlock));
	}

	SNode& node{ m_nodeBlocks.back()[m_numNodesTaken] };

	node.kind = kind;
	++m_numNodesTaken;

	return node;
}

//////////////////////////////////////////////////////////////////////////
SNode& CDocument::MakeBool(bool const value)
{
	SNode& node{ MakeNode(EKind::Bool) };

	node.isTrue = value;

	return node;
}

//////////////////////////////////////////////////////////////////////////
SNode& CDocument::MakeText(std::string_view const text)
{
	SNode& node{ MakeNode(EKind::Text) };

	node.text = Keep(text);

	return node;
}

//////////////////////////////////////////////////////////////////////////
SNode& CDocument::MakeNumber(float const value)
{
	return std::isfinite(value) ? MakeNumberNode(*this, value) : MakeNode(EKind::Null);
}

//////////////////////////////////////////////////////////////////////////
SNode& CDocument::MakeNumber(double const value)
{
	return std::isfinite(value) ? MakeNumberNode(*this, value) : MakeNode(EKind::Null);
}

//////////////////////////////////////////////////////////////////////////
SNode& CDocument::MakeNumber(int64_t const value)
{
	return MakeNumberNode(*this, value);
}

//////////////////////////////////////////////////////////////////////////
SNode& CDocument::MakeNumber(uint64_t const value)
{
	return MakeNumberNode(*this, value);
}

//////////////////////////////////////////////////////////////////////////
SNode& CDocument::AddChild(SNode& object, std::string_view const key, SNode& child) const
{
	TGE_ASSERT(object.kind == EKind::Object, "Only an object's children have keys");

	child.key = key;
	AppendChild(object, child);

	return child;
}

//////////////////////////////////////////////////////////////////////////
std::string_view CDocument::Keep(std::string_view const text)
{
	char* const pKept{ TakeCharacters(text.size()) };

	if (!text.empty())
	{
		std::memcpy(pKept, text.data(), text.size());
	}

	return std::string_view{ pKept, text.size() };
}

//////////////////////////////////////////////////////////////////////////
char* CDocument::TakeCharacters(size_t const numCharacters)
{
	if ((m_numCharactersInBlock - m_numCharactersTaken) < numCharacters)
	{
		m_numCharactersInBlock = std::max({ m_numCharactersInBlock, LeastCharactersInBlock, numCharacters });
		m_numCharactersTaken   = 0u;
		m_characterBlocks.emplace_back(std::make_unique_for_overwrite<char[]>(m_numCharactersInBlock));
	}

	char* const pTaken{ m_characterBlocks.empty() ? nullptr : (m_characterBlocks.back().get() + m_numCharactersTaken) };

	m_numCharactersTaken += numCharacters;

	return pTaken;
}
} // namespace Tge::Json
