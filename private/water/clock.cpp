#include <tge/water/clock.hpp>

#include <cmath>

namespace Tge::Water
{
//////////////////////////////////////////////////////////////////////////
uint32_t GetLoopFraction(double const seconds)
{
	double const numLoops{ seconds / LoopSeconds };

	// A time a hair below a whole loop rounds up to all of it, which 32 bits do not hold.
	return static_cast<uint32_t>(static_cast<uint64_t>((numLoops - std::floor(numLoops)) * 0x1p32));
}
} // namespace Tge::Water
