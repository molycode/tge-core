#include "thread_pool.hpp"

#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

using namespace Tge::Threading;

//////////////////////////////////////////////////////////////////////////
// Work that comes as the worker is about to lie down. It is the only one, as another would take what it was not woken for.
// Negative control: a worker that lets the lock go between its look at the queue and its sleep, and leaves the work undone.
TEST(ThreadPool, WorkIsDoneThatComesAsTheWorkerLiesDown)
{
	constexpr uint32_t    NumRounds{ 50000u };
	constexpr uint32_t    NumYields{ 10000u };
	constexpr uint32_t    MostAttempts{ NumYields + 2000u };
	std::atomic<uint32_t> numDone{ 0u };
	CThreadPool           pool{ 1u };

	for (uint32_t round{ 1u }; round <= NumRounds; ++round)
	{
		pool.Execute([&numDone]() { numDone.fetch_add(1u, std::memory_order_release); });

		for (uint32_t attempt{ 0u }; (attempt < MostAttempts) && (numDone.load(std::memory_order_acquire) != round); ++attempt)
		{
			// The next work has to come at once: a look at a clock in each round is enough to miss the moment.
			if (attempt < NumYields)
			{
				std::this_thread::yield();
			}
			else
			{
				std::this_thread::sleep_for(std::chrono::milliseconds{ 10 });
			}
		}

		ASSERT_EQ(numDone.load(), round) << "nobody woke the worker";
	}
}
