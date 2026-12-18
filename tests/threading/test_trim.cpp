#include <tge/memory/trim.hpp>
#include <tge/threading/job_group.hpp>
#include <tge/threading/job_system.hpp>

#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <thread>
#include <vector>
#include <unistd.h>

namespace
{
// 256 MiB of small blocks, which fill the pages of the heap that made them.
constexpr size_t BlockSize{ 1024u };
constexpr size_t NumBlocks{ 262144u };
constexpr size_t Total{ BlockSize * NumBlocks };

// A worker's heap is reaped only once it waits for work, a moment after its job ends.
constexpr uint32_t                  MaxAttempts{ 200u };
constexpr std::chrono::milliseconds Attempt{ 10 };

//////////////////////////////////////////////////////////////////////////
size_t ResidentBytes()
{
	std::ifstream statm{ "/proc/self/statm" };
	size_t        numPages{ 0u };
	size_t        numResident{ 0u };
	statm >> numPages >> numResident;

	return numResident * static_cast<size_t>(sysconf(_SC_PAGESIZE));
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// What a worker made and the main thread freed stays with the worker's heap until a trim gives it back.
TEST(MemoryTrim, WhatAWorkerMadeAndAnotherFreedGoesBack)
{
	ASSERT_GT(Tge::Threading::GetNumThreads(), 0u);

	std::vector<std::unique_ptr<std::byte[]>> blocks(NumBlocks);
	Tge::Threading::CJobGroup                 group;
	std::atomic<bool>                         isMade{ false };
	std::thread::id                           maker;

	group.SubmitJob([&blocks, &isMade, &maker]()
	{
		maker = std::this_thread::get_id();

		for (std::unique_ptr<std::byte[]>& block : blocks)
		{
			block = std::make_unique_for_overwrite<std::byte[]>(BlockSize);
			std::memset(block.get(), 1, BlockSize);
		}

		isMade.store(true, std::memory_order_release);
	});

	// Not Wait alone: it may run the job on this thread.
	while (!isMade.load(std::memory_order_acquire))
	{
		std::this_thread::sleep_for(Attempt);
	}

	group.Wait();
	ASSERT_NE(maker, std::this_thread::get_id());

	size_t const peak{ ResidentBytes() };
	blocks.clear();

	size_t resident{ peak };

	for (uint32_t attempt{ 0u }; attempt < MaxAttempts && resident + Total / 2u > peak; ++attempt)
	{
		Tge::Memory::Trim();
		resident = ResidentBytes();

		if (resident + Total / 2u > peak)
		{
			std::this_thread::sleep_for(Attempt);
		}
	}

	EXPECT_LE(resident + Total / 2u, peak) << "resident " << resident / (1024u * 1024u) << " MiB of a peak of "
	                                       << peak / (1024u * 1024u) << " MiB";
}
