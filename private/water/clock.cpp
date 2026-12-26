#include <tge/water/clock.hpp>

#include <cmath>

namespace Tge::Water
{
//////////////////////////////////////////////////////////////////////////
uint32_t GetLoopFraction(double const seconds)
{
	double const numLoops{ seconds / LoopSeconds };

	return static_cast<uint32_t>((numLoops - std::floor(numLoops)) * 0x1p32);
}
} // namespace Tge::Water
