#pragma once

namespace Tge::Memory
{
// After a peak, as at a load's end: the heaps give the system back what they hold free, and their next allocations
// fault it in again.
void Trim();
} // namespace Tge::Memory
