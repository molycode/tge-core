#include "write_file_atomically_test.hpp"
#include <gtest/gtest.h>
#include <tge/io/file_reader.hpp>
#include <tge/io/write_file_atomically.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

using namespace Tge::IO;
using namespace Tge::IO::Tests;

namespace
{
//////////////////////////////////////////////////////////////////////////
std::string ReadPart(CFileReader const& reader, uint64_t const offset, size_t const size)
{
	std::string text(size, '-');

	return reader.Read(offset, std::as_writable_bytes(std::span{ text })).has_value() ? text : "none";
}
} // namespace

//////////////////////////////////////////////////////////////////////////
TEST_F(CWriteFileAtomicallyTest, PartsOfAFileAreRead)
{
	ASSERT_TRUE(WriteFileAtomically(m_file, "0123456789").has_value());

	CFileReader reader;
	ASSERT_TRUE(reader.Open(m_file).has_value());
	EXPECT_EQ(reader.GetSize(), 10u);
	EXPECT_EQ(ReadPart(reader, 7u, 3u), "789");
	EXPECT_EQ(ReadPart(reader, 0u, 4u), "0123");
	EXPECT_EQ(ReadPart(reader, 8u, 3u), "none") << "beyond its end";
}

//////////////////////////////////////////////////////////////////////////
TEST_F(CWriteFileAtomicallyTest, AnOpenFileStaysTheOneItWas)
{
	ASSERT_TRUE(WriteFileAtomically(m_file, "before").has_value());

	CFileReader reader;
	ASSERT_TRUE(reader.Open(m_file).has_value());
	ASSERT_TRUE(WriteFileAtomically(m_file, "after").has_value());

	EXPECT_EQ(ReadPart(reader, 0u, 6u), "before");
	EXPECT_EQ(ReadText(m_file), "after");
}

//////////////////////////////////////////////////////////////////////////
TEST_F(CWriteFileAtomicallyTest, WhatIsNoFileIsNotOpened)
{
	EXPECT_EQ(CFileReader{}.Open(m_folder / "missing").error(), std::errc::no_such_file_or_directory);
	EXPECT_EQ(CFileReader{}.Open(m_folder).error(), std::errc::is_a_directory);
}
