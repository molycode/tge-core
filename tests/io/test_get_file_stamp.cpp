#include "read_whole_file_test.hpp"
#include "test_support.hpp"
#include <gtest/gtest.h>
#include <tge/io/get_file_stamp.hpp>
#include <chrono>
#include <cstdint>
#include <filesystem>

using namespace Tge::IO;
using namespace Tge::IO::Tests;

namespace
{
using CGetFileStampTest = CReadWholeFileTest;
} // namespace

//////////////////////////////////////////////////////////////////////////
TEST_F(CGetFileStampTest, AMissingFileHasNone)
{
	EXPECT_EQ(GetFileStamp(m_folder / "missing.txt"), 0u);
}

//////////////////////////////////////////////////////////////////////////
TEST_F(CGetFileStampTest, AFileLeftAloneKeepsItsOwn)
{
	WriteText(m_folder / "file.txt", "wood");

	uint64_t const stamp{ GetFileStamp(m_folder / "file.txt") };

	EXPECT_NE(stamp, 0u);
	EXPECT_EQ(GetFileStamp(m_folder / "file.txt"), stamp);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: the stamp of the size alone.
TEST_F(CGetFileStampTest, AFileWrittenLaterHasAnotherOfTheSameSize)
{
	WriteText(m_folder / "file.txt", "wood");

	uint64_t const stamp{ GetFileStamp(m_folder / "file.txt") };

	std::filesystem::last_write_time(m_folder / "file.txt", std::filesystem::last_write_time(m_folder / "file.txt") + std::chrono::seconds{ 1 });

	EXPECT_NE(GetFileStamp(m_folder / "file.txt"), stamp);
}

//////////////////////////////////////////////////////////////////////////
// What an archive unpacked over a file does, which sets the write time it was packed with.
// Negative control: the stamp of the write time alone.
TEST_F(CGetFileStampTest, AFileOfAnotherSizeHasAnotherOfTheSameWriteTime)
{
	WriteText(m_folder / "file.txt", "wood");

	uint64_t const stamp{ GetFileStamp(m_folder / "file.txt") };
	auto const     writeTime{ std::filesystem::last_write_time(m_folder / "file.txt") };

	WriteText(m_folder / "file.txt", "stone");
	std::filesystem::last_write_time(m_folder / "file.txt", writeTime);

	EXPECT_NE(GetFileStamp(m_folder / "file.txt"), stamp);
}
