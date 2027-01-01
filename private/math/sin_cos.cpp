#include <tge/math/sin_cos.hpp>

#include <tge/math/constants.hpp>

#include <cmath>
#include <cstdint>

namespace Tge::Math
{
//////////////////////////////////////////////////////////////////////////
SSinCos GetSinCos(float const radians)
{
	// To within an eighth of a turn round the nearest quarter, a quarter being taken off in three parts that hold more digits than one.
	float const quarters{ std::floor(radians * (2.0f / Pi) + 0.5f) };
	float const rest{ ((radians - quarters * 1.5703125f) - quarters * 4.837512969970703125e-4f) - quarters * 7.54978995489188216e-8f };
	float const squared{ rest * rest };
	float const sine{ rest + rest * squared * (-1.6666654611e-1f + squared * (8.3321608736e-3f - squared * 1.9515295891e-4f)) };
	float const cosine{ 1.0f - 0.5f * squared + squared * squared * (4.166664568298827e-2f + squared * (-1.388731625493765e-3f + squared * 2.443315711809948e-5f)) };
	SSinCos     result{ sine, cosine };

	switch (static_cast<uint32_t>(static_cast<int32_t>(quarters)) & 3u)
	{
		case 1u:
		{
			result = SSinCos{ cosine, -sine };
			break;
		}
		case 2u:
		{
			result = SSinCos{ -sine, -cosine };
			break;
		}
		case 3u:
		{
			result = SSinCos{ -cosine, sine };
			break;
		}
		default:
		{
			break;
		}
	}

	return result;
}
} // namespace Tge::Math
