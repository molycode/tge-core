#pragma once

#include <tge/math/types.hpp>
#include <tge/non_copyable.hpp>
#include <tge/water/shallows.hpp>
#include <array>
#include <cstdint>
#include <vector>

namespace Tge
{
namespace Wind
{
struct SWind;
} // namespace Wind

namespace Water
{
struct SWaves;

// How high the sea stands at a place, without a renderer: every wave longer than a metre, and the same ones a renderer draws.
// Any number of threads may ask it, none while one changes it.
class CWaveField final : SNoCopyNoMove
{
public:

	CWaveField() = default;

	void Initialize(SWaves const& waves, Wind::SWind const& wind);
	void Terminate();

	void SetSea(SWaves const& waves, Wind::SWind const& wind);
	void SetTime(double seconds);

	// Places are (x, z) in m, heights m above the sea's level.
	float      GetHeight(Math::Vec2 const& place) const;
	Math::Vec3 GetDisplacement(Math::Vec2 const& restingPlace) const;

	// The same where the water is so deep, m, which flattens the waves. Below 0 on a beach that is dry at rest.
	float      GetHeight(Math::Vec2 const& place, float depth) const;
	Math::Vec3 GetDisplacement(Math::Vec2 const& restingPlace, float depth) const;

	// Where the water rests that stands at a place now. Of two fields a moment apart its displacements differ by the way it went, so it says how fast the water is.
	Math::Vec2 FindRestingPlace(Math::Vec2 const& place, float depth) const;

	// What the depth there leaves of the waves, for who asks several things of one place.
	SShoal     GetShoal(float const depth) const { return Water::GetShoal(m_shallows, depth); }
	Math::Vec3 GetDisplacement(Math::Vec2 const& restingPlace, SShoal const& shoal) const { return Math::Vec3{ SumBands(restingPlace, shoal.shares) }; }
	Math::Vec2 FindRestingPlace(Math::Vec2 const& place, SShoal const& shoal) const { return FindRestingPlace(place, shoal.shares); }

private:

	static constexpr uint32_t NumFieldBands{ 3u };

	// A wave and the one that runs against it, whose sum is real.
	struct SWavePair final
	{
		uint32_t   index{ 0u };
		uint32_t   opposite{ 0u };
		uint32_t   numTurns{ 0u };
		Math::Vec2 amplitude{ 0.0f };
		Math::Vec2 oppositeAmplitude{ 0.0f };
		Math::Vec2 direction{ 0.0f };
	};

	struct SGrid final
	{
		std::vector<float> real;
		std::vector<float> imaginary;
	};

	using TShares = std::array<float, NumBands>;

	float      FindHeight(Math::Vec2 const& place, TShares const& shares) const;
	Math::Vec2 FindRestingPlace(Math::Vec2 const& place, TShares const& shares) const;
	Math::Vec4 SumBands(Math::Vec2 const& restingPlace, TShares const& shares) const;
	void Evaluate();
	void EvaluateBand(uint32_t band);
	void Transform(SGrid& grid);
	void TransformRows(SGrid& grid);

	std::array<std::vector<SWavePair>, NumFieldBands>  m_pairs;
	std::array<std::vector<Math::Vec4>, NumFieldBands> m_splines;  // of the displacement, a cubic B-spline's coefficients, and a fourth number so that a place is one load
	std::vector<Math::Vec2>                            m_roots;
	SGrid                                              m_heights;
	SGrid                                              m_shifts;
	SGrid                                              m_scratch;
	SShallows                                          m_shallows;
	float                                              m_choppiness{ 0.0f };
	uint32_t                                           m_loopFraction{ 0u };
};
} // namespace Water
} // namespace Tge
