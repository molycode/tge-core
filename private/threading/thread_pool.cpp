#include "thread_pool.hpp"
#include <tge/threading/job_system.hpp>
#include <tge/threading/thread_name.hpp>
#include <format>

namespace Tge
{
namespace Memory::Internal
{
void BeginIdle();
void EndIdle();
} // namespace Memory::Internal

namespace Threading
{
CThreadPool* gThreadPool = nullptr;

//////////////////////////////////////////////////////////////////////////
CThreadPool::CThreadPool(size_t numThreads)
	: m_numThreads(numThreads)
	, m_sleepers(numThreads)
{
	m_threads.reserve(numThreads);

	for (size_t i = 0; i < numThreads; ++i)
	{
		m_threads.emplace_back(&CThreadPool::WorkerThread, this, i);
	}
}

//////////////////////////////////////////////////////////////////////////
CThreadPool::~CThreadPool()
{
	Terminate();
}

//////////////////////////////////////////////////////////////////////////
void CThreadPool::Execute(std::function<void()> work, EJobPriority priority)
{
	if (work)
	{
		std::unique_lock<std::mutex> lock(m_queueMutex);
		m_workQueue.push(SWorkItem{std::move(work), priority, m_nextSequence});
		++m_nextSequence;
		m_sleepers.WakeLatest(lock);
	}
}

//////////////////////////////////////////////////////////////////////////
void CThreadPool::Terminate()
{
	{
		std::lock_guard<std::mutex> lock(m_queueMutex);
		m_shouldTerminate.store(true, std::memory_order_relaxed);
		m_sleepers.WakeAll();
	}

	for (std::thread& thread : m_threads)
	{
		if (thread.joinable())
		{
			thread.join();
		}
	}

	// Workers drain the queue before they exit; without any, the caller does, so no queued work is dropped.
	if (m_threads.empty())
	{
		RunQueued(std::chrono::steady_clock::time_point::max());
	}

	m_threads.clear();
}

//////////////////////////////////////////////////////////////////////////
void CThreadPool::RunQueued(std::chrono::steady_clock::time_point const deadline)
{
	std::function<void()> work{ TakeWork() };

	while (work)
	{
		work();
		work = (std::chrono::steady_clock::now() < deadline) ? TakeWork() : std::function<void()>{};
	}
}

//////////////////////////////////////////////////////////////////////////
std::function<void()> CThreadPool::TakeWork()
{
	std::function<void()> work{};
	std::lock_guard<std::mutex> lock(m_queueMutex);

	if (!m_workQueue.empty())
	{
		work = std::move(const_cast<SWorkItem&>(m_workQueue.top()).work);
		m_workQueue.pop();
	}

	return work;
}

//////////////////////////////////////////////////////////////////////////
void CThreadPool::WorkerThread(size_t threadIndex)
{
	InitializeThread();
	SetCurrentThreadName(std::format("TgeWorker {}", threadIndex));

	while (true)
	{
		std::function<void()> work;
		bool                  isIdle{ false };

		{
			std::unique_lock<std::mutex> lock(m_queueMutex);
			isIdle = m_workQueue.empty() && !m_shouldTerminate.load();

			// Another thread may reap the heap's free memory while the worker waits.
			if (isIdle)
			{
				Memory::Internal::BeginIdle();
			}

			// Another worker may have taken by now what this one was woken for.
			while (!m_shouldTerminate.load() && m_workQueue.empty())
			{
				m_sleepers.Sleep(threadIndex, lock);
			}

			if (m_shouldTerminate.load() && m_workQueue.empty())
			{
				break;
			}

			if (!m_workQueue.empty())
			{
				work = std::move(const_cast<SWorkItem&>(m_workQueue.top()).work);
				m_workQueue.pop();
			}
		}

		// Outside the lock: it waits for a reap of the heap to finish.
		if (isIdle)
		{
			Memory::Internal::EndIdle();
		}

		if (work)
		{
			work();
		}
	}

	FinalizeThread();
}
} // namespace Threading
} // namespace Tge
