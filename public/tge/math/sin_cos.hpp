#pragma once

namespace Tge::Math
{
struct SSinCos final
{
	float sine{ 0.0f };
	float cosine{ 1.0f };
};

// The C library's differ from one to the next in the last bit. These are polynomials, within 2e-7 of the truth and the same on every
// machine, for what has to come out the same there. Up to some thousand turns.
SSinCos GetSinCos(float radians);
} // namespace Tge::Math
