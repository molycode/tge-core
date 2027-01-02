#include "sleepers.hpp"

namespace Tge::Threading
{
//////////////////////////////////////////////////////////////////////////
CSleepers::CSleepers(size_t const mostSleepers)
	: m_sleepers(mostSleepers)
{
}

//////////////////////////////////////////////////////////////////////////
void CSleepers::Sleep(size_t const sleeper, std::unique_lock<std::mutex>& lock)
{
	SSleeper& self{ m_sleepers[sleeper] };
	self.isWoken  = false;
	self.pEarlier = m_pLatest;
	m_pLatest     = &self;

	self.condition.wait(lock, [&self]() { return self.isWoken; });
}

//////////////////////////////////////////////////////////////////////////
void CSleepers::WakeLatest(std::unique_lock<std::mutex>& lock)
{
	SSleeper* const pSleeper{ TakeLatest() };
	lock.unlock();

	if (pSleeper != nullptr)
	{
		pSleeper->condition.notify_one();
	}
}

//////////////////////////////////////////////////////////////////////////
void CSleepers::WakeAll()
{
	for (SSleeper* pSleeper{ TakeLatest() }; pSleeper != nullptr; pSleeper = TakeLatest())
	{
		pSleeper->condition.notify_one();
	}
}

//////////////////////////////////////////////////////////////////////////
CSleepers::SSleeper* CSleepers::TakeLatest()
{
	SSleeper* const pLatest{ m_pLatest };

	if (pLatest != nullptr)
	{
		m_pLatest        = pLatest->pEarlier;
		pLatest->isWoken = true;
	}

	return pLatest;
}
} // namespace Tge::Threading
