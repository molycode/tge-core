#include "write_file_atomically_test.hpp"
#include <gtest/gtest.h>
#include <tge/io/append_to_file.hpp>
#include <tge/io/file_reader.hpp>
#include <array>
#include <cstddef>
#include <string_view>
#include <system_error>

using namespace Tge::IO;
using namespace Tge::IO::Tests;

namespace
{
using CAppendToFileTest = CWriteFileAtomicallyTest;
} // namespace

//////////////////////////////////////////////////////////////////////////
// Negative control: a file that is written from its beginning.
TEST_F(CAppendToFileTest, WhatFollowsTheBytesThatStayIsAnother)
{
	ASSERT_TRUE(WriteFileAtomically(m_file, "kept, torn by a crash").has_value());

	CFileReader reader;
	ASSERT_TRUE(reader.Open(m_file).has_value());

	ASSERT_TRUE(AppendToFile(m_file, 4u, [](TFileSink const& put)
	{
		std::error_code const error{ put(" and") };
		return (error == std::error_code{}) ? put(" new") : error;
	}).has_value());

	EXPECT_EQ(ReadText(m_file), "kept and new");

	std::array<std::byte, 4u> bytes{};
	ASSERT_TRUE(reader.Read(0u, bytes).has_value());
	EXPECT_EQ((std::string_view{ reinterpret_cast<char const*>(bytes.data()), bytes.size() }), "kept");
}

//////////////////////////////////////////////////////////////////////////
// Negative control: AppendToFile that cuts nothing after an error.
TEST_F(CAppendToFileTest, WhoeverGivesUpHalfWayLeavesWhatWasThere)
{
	ASSERT_TRUE(WriteFileAtomically(m_file, "before").has_value());

	std::expected<void, std::error_code> const written{ AppendToFile(m_file, 6u, [](TFileSink const& put)
	{
		static_cast<void>(put(" and half"));
		return std::make_error_code(std::errc::operation_canceled);
	}) };

	ASSERT_FALSE(written.has_value());
	EXPECT_EQ(written.error(), std::errc::operation_canceled);
	EXPECT_EQ(ReadText(m_file), "before");
}

//////////////////////////////////////////////////////////////////////////
TEST_F(CAppendToFileTest, NoFileIsMadeOrMadeLonger)
{
	auto const give = [](TFileSink const& put) { return put("text"); };

	EXPECT_FALSE(AppendToFile(m_file, 0u, give).has_value());
	EXPECT_EQ(CountEntries(m_folder), 0u);

	ASSERT_TRUE(WriteFileAtomically(m_file, "short").has_value());
	EXPECT_FALSE(AppendToFile(m_file, 100u, give).has_value());
	EXPECT_EQ(ReadText(m_file), "short");
}
