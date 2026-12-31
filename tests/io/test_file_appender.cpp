#include "write_file_atomically_test.hpp"
#include <gtest/gtest.h>
#include <tge/io/file_appender.hpp>
#include <tge/io/file_reader.hpp>
#include <tge/io/write_file_atomically.hpp>
#include <array>
#include <cstddef>
#include <string_view>
#include <system_error>

using namespace Tge::IO;
using namespace Tge::IO::Tests;

namespace
{
using CFileAppenderTest = CWriteFileAtomicallyTest;
} // namespace

//////////////////////////////////////////////////////////////////////////
// Negative control: CutTo that leaves the file standing at its beginning.
TEST_F(CFileAppenderTest, WhatFollowsTheBytesThatStayIsAnother)
{
	ASSERT_TRUE(WriteFileAtomically(m_file, "kept, torn by a crash").has_value());

	CFileReader reader;
	ASSERT_TRUE(reader.Open(m_file).has_value());

	CFileAppender appender;
	ASSERT_TRUE(appender.Open(m_file).has_value());
	EXPECT_EQ(appender.CutTo(4u), std::error_code{});
	EXPECT_EQ(appender.Write(" and"), std::error_code{});
	EXPECT_EQ(appender.Write(" new"), std::error_code{});
	EXPECT_EQ(appender.Flush(), std::error_code{});
	EXPECT_EQ(ReadText(m_file), "kept and new");

	std::array<std::byte, 4u> bytes{};
	ASSERT_TRUE(reader.Read(0u, bytes).has_value());
	EXPECT_EQ((std::string_view{ reinterpret_cast<char const*>(bytes.data()), bytes.size() }), "kept");
}

//////////////////////////////////////////////////////////////////////////
TEST_F(CFileAppenderTest, NoFileIsMadeOrMadeLonger)
{
	CFileAppender ofNone;
	EXPECT_FALSE(ofNone.Open(m_file).has_value());
	EXPECT_EQ(CountEntries(m_folder), 0u);

	ASSERT_TRUE(WriteFileAtomically(m_file, "short").has_value());
	CFileAppender appender;
	ASSERT_TRUE(appender.Open(m_file).has_value());
	EXPECT_NE(appender.CutTo(100u), std::error_code{});
	EXPECT_EQ(ReadText(m_file), "short");
}

//////////////////////////////////////////////////////////////////////////
// Two programs that save the same terrain at once wrote into each other's.
// Negative control: Open without the lock.
TEST_F(CFileAppenderTest, AFileIsHeldByOneAtATime)
{
	ASSERT_TRUE(WriteFileAtomically(m_file, "text").has_value());

	{
		CFileAppender first;
		CFileAppender second;
		ASSERT_TRUE(first.Open(m_file).has_value());

		std::expected<void, std::error_code> const opened{ second.Open(m_file) };
		ASSERT_FALSE(opened.has_value());
		EXPECT_EQ(opened.error(), std::errc::device_or_resource_busy);
	}

	CFileAppender after;
	EXPECT_TRUE(after.Open(m_file).has_value());
}
