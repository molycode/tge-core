#pragma once

namespace Tge::Memory
{
// After a peak, as at a load's end: the heaps give the system back what they hold free, and their next allocations
// fault it in again.
void Trim();

// The calling thread's heap alone, for a thread that cannot wait for the others': Trim takes tens of milliseconds after a
// large load, and any thread may call it.
void TrimThread();
} // namespace Tge::Memory
