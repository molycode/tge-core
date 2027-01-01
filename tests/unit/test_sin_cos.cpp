#include <tge/math/sin_cos.hpp>

#include <gtest/gtest.h>
#include <cmath>

//////////////////////////////////////////////////////////////////////////
// Negative control: leave the last term of either polynomial out.
TEST(SinCos, IsTrueForManyTurnsBothWays)
{
	for (float angle{ -40.0f }; angle < 40.0f; angle += 0.0137f)
	{
		Tge::Math::SSinCos const found{ Tge::Math::GetSinCos(angle) };

		EXPECT_NEAR(found.sine, std::sin(static_cast<double>(angle)), 4.0e-7) << angle;
		EXPECT_NEAR(found.cosine, std::cos(static_cast<double>(angle)), 4.0e-7) << angle;
	}
}
