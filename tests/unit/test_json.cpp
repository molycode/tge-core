#include <gtest/gtest.h>
#include <tge/json/document.hpp>
#include <tge/json/layout.hpp>
#include <tge/json/node.hpp>
#include <tge/json/print.hpp>
#include <tge/json/utf8.hpp>

#include <bit>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <random>
#include <string>
#include <string_view>

namespace
{
using Tge::Json::CDocument;
using Tge::Json::EKind;
using Tge::Json::FindChild;
using Tge::Json::SNode;
using Tge::Json::SParseError;

//////////////////////////////////////////////////////////////////////////
// "line:column message", empty for a text that is JSON.
std::string GetError(std::string_view const text)
{
	CDocument  document{};
	auto const parsed{ document.Parse(text) };

	return parsed.has_value() ? std::string{} : std::format("{}:{} {}", parsed.error().line, parsed.error().column, parsed.error().message);
}

//////////////////////////////////////////////////////////////////////////
// A text read and set again.
std::string Reprint(std::string_view const text, Tge::Json::SLayout const& layout)
{
	CDocument  document{};
	auto const parsed{ document.Parse(text) };

	return parsed.has_value() ? Tge::Json::Print(**parsed, layout) : std::string{ "no JSON" };
}

//////////////////////////////////////////////////////////////////////////
float ReadFloat(std::string_view const digits)
{
	CDocument document{};
	float     number{ std::numeric_limits<float>::quiet_NaN() };

	return Tge::Json::ToNumber(**document.Parse(digits), number) ? number : std::numeric_limits<float>::quiet_NaN();
}
} // namespace

//////////////////////////////////////////////////////////////////////////
TEST(Json, ATextIsReadAsItsNodesInTheirOrder)
{
	CDocument          document{};
	SNode const* const pRoot{ *document.Parse(R"({ "b": [1, true, null], "a": { "name": "stone" } })") };

	ASSERT_EQ(pRoot->kind, EKind::Object);
	ASSERT_EQ(pRoot->numChildren, 2u);
	EXPECT_EQ(pRoot->pFirst->key, "b");

	SNode const* const pList{ FindChild(*pRoot, "b") };

	ASSERT_EQ(pList->numChildren, 3u);
	EXPECT_EQ(pList->pFirst->text, "1");
	EXPECT_TRUE(pList->pFirst->pNext->isTrue);
	EXPECT_EQ(pList->pLast->kind, EKind::Null);
	EXPECT_EQ(FindChild(*FindChild(*pRoot, "a"), "name")->text, "stone");
	EXPECT_EQ(FindChild(*pRoot, "c"), nullptr);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: let WriteUtf8 write three bytes for what takes four, and the wave is none.
TEST(Json, EscapesAreReadAsTheCharactersTheyStandFor)
{
	CDocument document{};

	EXPECT_EQ((*document.Parse(R"("\"\\\/\b\f\n\r\t\u0041\u00fc\u20AC\uD83C\uDF0A and on")"))->text, "\"\\/\b\f\n\r\tA\u00fc\u20AC\U0001F30A and on");
	EXPECT_EQ((*document.Parse(R"("a\\")"))->text, "a\\");
	EXPECT_EQ((*document.Parse(R"(["\n", "after"])"))->pLast->text, "after");
}

//////////////////////////////////////////////////////////////////////////
// Some editors set one before every text they save.
TEST(Json, AByteOrderMarkBeforeATextIsPassedOver)
{
	EXPECT_EQ(GetError("\xEF\xBB\xBF{}"), "");
	EXPECT_FALSE(GetError("{}\xEF\xBB\xBF").empty());
}

//////////////////////////////////////////////////////////////////////////
TEST(Json, WhatIsNoJsonIsRefusedWithThePlace)
{
	EXPECT_EQ(GetError(""), "1:1 expected a value");
	EXPECT_EQ(GetError("{\n  \"a\": 1\n  \"b\": 2\n}"), "3:3 expected ',' or '}'");
	EXPECT_EQ(GetError("[1, 2,]"), "1:7 expected a value");
	EXPECT_EQ(GetError("{ \"a\" 1 }"), "1:7 expected ':'");
	EXPECT_EQ(GetError("{ a: 1 }"), "1:3 expected a key in quotes");
	EXPECT_EQ(GetError("[1] 2"), "1:5 expected the end of the text");
	EXPECT_EQ(GetError("\"open"), "1:6 a text without its closing quote");
	EXPECT_EQ(GetError("\"a\nb\""), "1:3 a control character in a text, which has to be escaped");
	EXPECT_EQ(GetError("\"\\x\""), "1:3 an escape that JSON does not have");
	EXPECT_EQ(GetError(R"("\uD83C")"), "1:8 half a character: a surrogate without its other half");
	EXPECT_EQ(GetError("\"\xC3\x28\""), "1:2 a text that is not UTF-8");
	EXPECT_EQ(GetError("tru"), "1:1 expected a value");

	for (std::string_view const number : { "-", "1.", "1e", "1e+", ".5", "+1" })
	{
		EXPECT_FALSE(GetError(number).empty()) << number;
	}

	// Two numbers, not one.
	EXPECT_FALSE(GetError("01").empty());
}

//////////////////////////////////////////////////////////////////////////
// Without the limit a text of a few megabytes ends the program.
TEST(Json, AValueNestedDeeperThanTheLimitIsRefused)
{
	std::string const deepest{ std::string(CDocument::MaxDepth, '[') + std::string(CDocument::MaxDepth, ']') };

	EXPECT_EQ(GetError(deepest), "");
	EXPECT_EQ(GetError(std::string(4'000'000u, '[')), std::format("1:{} nested too deep", CDocument::MaxDepth + 2u));
}

//////////////////////////////////////////////////////////////////////////
TEST(Json, ANumberIsTakenAsTheTypeThatHoldsIt)
{
	CDocument document{};
	int64_t   whole{ 0 };
	uint64_t  count{ 0u };

	EXPECT_EQ(ReadFloat("0.53"), 0.53f);
	EXPECT_EQ(ReadFloat("0.5299999713897705"), 0.53f);
	EXPECT_EQ(ReadFloat("-12e2"), -1200.0f);
	EXPECT_EQ(ReadFloat("3.4028235e38"), std::numeric_limits<float>::max());
	EXPECT_TRUE(std::isnan(ReadFloat("1e39")));
	EXPECT_TRUE(std::isnan(ReadFloat("1e999999999999999999999")));

	EXPECT_TRUE(ToNumber(**document.Parse("-7"), whole));
	EXPECT_EQ(whole, -7);
	EXPECT_FALSE(ToNumber(**document.Parse("-7"), count));
	EXPECT_FALSE(ToNumber(**document.Parse("7.0"), whole));
	EXPECT_FALSE(ToNumber(**document.Parse("99999999999999999999"), whole));
	EXPECT_FALSE(ToNumber(**document.Parse("\"7\""), whole));
	EXPECT_EQ(whole, -7);
}

//////////////////////////////////////////////////////////////////////////
// from_chars says the same of a number too small as of one too large.
// Negative control: return false from IsTooSmall, and the first three are no numbers.
TEST(Json, ANumberTooNearToNothingForItsTypeIsNothing)
{
	EXPECT_EQ(ReadFloat("1e-60"), 0.0f);
	EXPECT_EQ(ReadFloat("-0." + std::string(80u, '0') + "1"), 0.0f);
	EXPECT_EQ(ReadFloat("1e-99999999999999999999"), 0.0f);
	EXPECT_TRUE(std::isnan(ReadFloat("1" + std::string(60u, '0') + "e-5")));
	EXPECT_TRUE(std::isnan(ReadFloat("1e9223372036854775807")));
	EXPECT_EQ(ReadFloat("0.1e-9223372036854775808"), 0.0f);
}

//////////////////////////////////////////////////////////////////////////
TEST(Json, AMadeNumberHasTheFewestDigitsThatReadBack)
{
	CDocument document{};

	EXPECT_EQ(document.MakeNumber(0.53f).text, "0.53");
	EXPECT_EQ(document.MakeNumber(16.0f).text, "16");
	EXPECT_EQ(document.MakeNumber(-0.0f).text, "0");
	EXPECT_EQ(document.MakeNumber(1.0e-7f).text, "1e-07");
	EXPECT_EQ(document.MakeNumber(100'000.0f).text, "100000");
	EXPECT_EQ(document.MakeNumber(0.1).text, "0.1");
	EXPECT_EQ(document.MakeNumber(std::numeric_limits<float>::infinity()).kind, EKind::Null);
	EXPECT_EQ(document.MakeNumber(uint64_t{ 18'446'744'073'709'551'615u }).text, "18446744073709551615");
}

//////////////////////////////////////////////////////////////////////////
TEST(Json, EveryFloatReadsBackFromItsDigits)
{
	std::mt19937_64 random{ 7u };

	for (uint32_t trial{ 0u }; trial < 20'000u; ++trial)
	{
		float const value{ std::bit_cast<float>(static_cast<uint32_t>(random())) };

		if (std::isfinite(value))
		{
			CDocument document{};

			ASSERT_EQ(ReadFloat(document.MakeNumber(value).text), value);
		}
	}
}

//////////////////////////////////////////////////////////////////////////
TEST(Json, AChildIsTakenOutAndPutElsewhere)
{
	CDocument document{};
	SNode&    root{ **document.Parse(R"({ "a": 1, "b": { }, "c": 3 })") };

	for (std::string_view const key : { "a", "c" })
	{
		SNode& child{ *FindChild(root, key) };

		RemoveChild(root, child);
		document.AddChild(*FindChild(root, "b"), key, child);
	}

	EXPECT_EQ(Tge::Json::Print(root, Tge::Json::FittedLayout), "{\n\t\"b\": { \"a\": 1, \"c\": 3 }\n}\n");
}

//////////////////////////////////////////////////////////////////////////
TEST(Json, TheSplitLayoutHasALineAKeyInTheirAlphabet)
{
	EXPECT_EQ(Reprint(R"({ "b": [1, 2.5, 0], "a": { "z": "\n", "k": [] }, "c": [[1], [2]], "d": {} })", Tge::Json::SplitLayout),
	          "{\n"
	          "  \"a\": {\n"
	          "    \"k\": [],\n"
	          "    \"z\": \"\\n\"\n"
	          "  },\n"
	          "  \"b\": [1, 2.5, 0],\n"
	          "  \"c\": [\n"
	          "    [1],\n"
	          "    [2]\n"
	          "  ],\n"
	          "  \"d\": {}\n"
	          "}\n");
}

//////////////////////////////////////////////////////////////////////////
// 120 columns of which a tab takes two, so the first list just fits and the second just does not.
// Negative control: count a tab as one column, and the second stays on its line.
TEST(Json, TheFittedLayoutSplitsWhatIsWiderThanALine)
{
	std::string const fits{ std::string(109u, 'x') };
	std::string const text{ Reprint(std::format(R"({{ "a": ["{}"], "b": ["{}"], "c": [{{ "k": 1 }}] }})", fits.substr(1u), fits), Tge::Json::FittedLayout) };

	EXPECT_EQ(text, std::format("{{\n\t\"a\": [\"{}\"],\n\t\"b\": [\n\t\t\"{}\"\n\t],\n\t\"c\": [ {{ \"k\": 1 }} ]\n}}\n", fits.substr(1u), fits));
}

//////////////////////////////////////////////////////////////////////////
TEST(Json, WhatIsNoUtf8IsPrintedAsTheReplacementCharacter)
{
	CDocument document{};

	EXPECT_EQ(Tge::Json::Print(document.MakeText("a\xFFz"), Tge::Json::SplitLayout), "\"a\uFFFDz\"\n");
	EXPECT_FALSE(Tge::Json::IsUtf8("\xC0\x80"));          // overlong
	EXPECT_FALSE(Tge::Json::IsUtf8("\xED\xA0\x80"));      // a surrogate
	EXPECT_FALSE(Tge::Json::IsUtf8("\xF4\x90\x80\x80"));  // past the last character
	EXPECT_TRUE(Tge::Json::IsUtf8("\U0010FFFF"));
}

//////////////////////////////////////////////////////////////////////////
// Texts cut and altered at random: each is read or refused, and what is read is set as a text that reads as the same.
TEST(Json, NoDamagedTextEndsTheProgram)
{
	std::string const whole{ R"({ "models": [{ "path": "a\u00fc\n", "position": [1.5, -2e3, 0] }, null], "x": { "y": true }, "z": "\uD83C\uDF0A" })" };
	std::mt19937_64   random{ 11u };
	uint32_t          numRead{ 0u };
	auto const        takeBelow = [&random](size_t const end) { return static_cast<size_t>(random() % end); };

	for (uint32_t trial{ 0u }; trial < 20'000u; ++trial)
	{
		std::string text{ whole };

		for (size_t edit{ takeBelow(4u) }; edit > 0u; --edit)
		{
			size_t const at{ takeBelow(text.size()) };

			text[at] = (takeBelow(2u) == 0u) ? static_cast<char>(takeBelow(256u)) : whole[takeBelow(whole.size())];
		}

		text.resize((takeBelow(3u) == 0u) ? takeBelow(text.size()) : text.size());

		std::string const once{ Reprint(text, Tge::Json::SplitLayout) };

		if (once != "no JSON")
		{
			++numRead;
			ASSERT_EQ(Reprint(once, Tge::Json::SplitLayout), once) << text;
		}
	}

	EXPECT_GT(numRead, 1'000u);
}
