#include "sleepers.hpp"

#include <gtest/gtest.h>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

using namespace Tge::Threading;

namespace
{
// Determinism note: a thread counts itself under the lock that it gives up by lying down, so whoever reads the count knows that it lies.
class CSleepersTest : public ::testing::Test
{
protected:

	static constexpr uint32_t NumThreads{ 3u };

	// One after another, each once the one before lies.
	void LayDown()
	{
		for (uint32_t i{ 0u }; i < NumThreads; ++i)
		{
			m_threads.emplace_back([this, i]()
			{
				std::unique_lock<std::mutex> lock{ m_mutex };
				++m_numLying;
				m_sleepers.Sleep(i, lock);
				m_woken.push_back(i);
			});

			WaitUntil([this, i]() { return m_numLying == i + 1u; });
		}
	}

	void WaitUntil(std::function<bool()> const& isSo)
	{
		for (bool isDone{ false }; !isDone;)
		{
			std::this_thread::yield();
			std::lock_guard<std::mutex> const lock{ m_mutex };
			isDone = isSo();
		}
	}

	void TearDown() override
	{
		for (std::thread& thread : m_threads)
		{
			thread.join();
		}
	}

	std::mutex               m_mutex;
	CSleepers                m_sleepers{ NumThreads };
	std::vector<std::thread> m_threads;
	std::vector<uint32_t>    m_woken;
	uint32_t                 m_numLying{ 0u };
};
} // namespace

//////////////////////////////////////////////////////////////////////////
// Negative control: the chain walked to its other end.
TEST_F(CSleepersTest, TheLastToLieDownIsWokenFirst)
{
	LayDown();

	for (uint32_t i{ 0u }; i < NumThreads; ++i)
	{
		{
			std::unique_lock<std::mutex> lock{ m_mutex };
			m_sleepers.WakeLatest(lock);
		}

		WaitUntil([this, i]() { return m_woken.size() == i + 1u; });
	}

	EXPECT_EQ(m_woken, (std::vector<uint32_t>{ 2u, 1u, 0u }));
}
