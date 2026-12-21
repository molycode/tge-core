#include <tge/memory/trim.hpp>
#include <tge/platform.hpp>

#ifdef TGE_GLOBAL_ALLOCATOR_ENABLED
#include <rpmalloc/rpmalloc.h>
#endif // TGE_GLOBAL_ALLOCATOR_ENABLED

#include <cstddef>
#if defined(TGE_PLATFORM_LINUX) || defined(TGE_PLATFORM_WINDOWS)
#include <malloc.h>
#endif // defined(TGE_PLATFORM_LINUX) || defined(TGE_PLATFORM_WINDOWS)

namespace Tge::Memory
{
#ifdef TGE_GLOBAL_ALLOCATOR_ENABLED
namespace
{
// rpmalloc_reap_idle_heaps reaps no more a call.
constexpr size_t MaxReapsACall{ 64u };
} // namespace
#endif // TGE_GLOBAL_ALLOCATOR_ENABLED

//////////////////////////////////////////////////////////////////////////
void TrimThread()
{
#ifdef TGE_GLOBAL_ALLOCATOR_ENABLED
	rpmalloc_thread_trim();
#endif // TGE_GLOBAL_ALLOCATOR_ENABLED
}

//////////////////////////////////////////////////////////////////////////
void Trim()
{
#ifdef TGE_GLOBAL_ALLOCATOR_ENABLED
	TrimThread();

	// The heaps of the workers waiting for work.
	size_t numReaped{ MaxReapsACall };

	while (numReaped == MaxReapsACall)
	{
		numReaped = rpmalloc_reap_idle_heaps(0u, 0u);
	}
#endif // TGE_GLOBAL_ALLOCATOR_ENABLED

	// Third-party code allocates through the C runtime.
#if defined(TGE_PLATFORM_LINUX)
	malloc_trim(0);
#elif defined(TGE_PLATFORM_WINDOWS)
	_heapmin();
#elif defined(TGE_PLATFORM_WEB)
	// A wasm32 heap never shrinks.
#else
#error "Unsupported platform"
#endif // defined(TGE_PLATFORM_LINUX)
}
} // namespace Tge::Memory
