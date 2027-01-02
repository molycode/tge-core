#pragma once

#include <tge/non_copyable.hpp>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <vector>

namespace Tge::Threading
{
// The workers that wait for work. The one that lay down last is woken first: its caches still hold the most of what it worked on.
// Every call is made with the lock held that the sleepers give up.
class CSleepers final : private SNoCopyNoMove
{
public:

	explicit CSleepers(size_t mostSleepers);

	// Until one of the two below wakes it. Each has a number of its own, below the most there can be.
	void Sleep(size_t sleeper, std::unique_lock<std::mutex>& lock);

	// Lets the lock go before it wakes anybody: who is woken needs it at once.
	void WakeLatest(std::unique_lock<std::mutex>& lock);
	void WakeAll();

private:

	struct SSleeper final
	{
		std::condition_variable condition;
		SSleeper*               pEarlier{ nullptr };
		bool                    isWoken{ false };
	};

	SSleeper* TakeLatest();

	std::vector<SSleeper> m_sleepers;
	SSleeper*             m_pLatest{ nullptr };
};
} // namespace Tge::Threading
