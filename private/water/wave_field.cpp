#include <tge/water/wave_field.hpp>

#include "wave_index.hpp"
#include <tge/assert.hpp>
#include <tge/math/constants.hpp>
#include <tge/math/functions.hpp>
#include <tge/math/sin_cos.hpp>
#include <tge/water/bands.hpp>
#include <tge/water/clock.hpp>
#include <tge/water/spectrum.hpp>
#include <tge/water/waves.hpp>
#include <tge/wind/wind.hpp>

#include <cmath>
#include <utility>

namespace Tge::Water
{
namespace
{
// Holds every wave of the bands asked: none makes more than 48 turns across its patch.
constexpr uint32_t Resolution{ 128u };
constexpr uint32_t NumPlaces{ Resolution * Resolution };
constexpr uint32_t NumSearchRounds{ 4u };

constexpr std::array<float, NumBands> Whole{ 1.0f, 1.0f, 1.0f, 1.0f };

//////////////////////////////////////////////////////////////////////////
constexpr uint32_t GetOpposite(uint32_t const index)
{
	return (Resolution - index) % Resolution;
}

// Without the call that std::floor is where the processor may be an old one.
//////////////////////////////////////////////////////////////////////////
int32_t FindFloor(float const a)
{
	int32_t const towardsZero{ static_cast<int32_t>(a) };

	return towardsZero - static_cast<int32_t>(static_cast<float>(towardsZero) > a);
}

// The cubic B-spline's weights of the four places round a fraction between the middle two.
//////////////////////////////////////////////////////////////////////////
Math::Vec4 GetSplineWeights(float const fraction)
{
	float const rest{ 1.0f - fraction };
	float const squared{ fraction * fraction };
	float const cubed{ squared * fraction };

	return Math::Vec4{ rest * rest * rest, 3.0f * cubed - 6.0f * squared + 4.0f, -3.0f * cubed + 3.0f * squared + 3.0f * fraction + 1.0f, cubed } * (1.0f / 6.0f);
}

// What the spline leaves of a wave at the places themselves. Divided out of the spectrum, it makes the spline run through them.
//////////////////////////////////////////////////////////////////////////
float GetSplineShare(int32_t const waveIndex)
{
	return (2.0f + Math::GetSinCos(Math::TwoPi * static_cast<float>(waveIndex) / static_cast<float>(Resolution)).cosine) / 3.0f;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
void CWaveField::Initialize(SWaves const& waves, Wind::SWind const& wind)
{
	m_roots.resize(Resolution / 2u);

	for (uint32_t i = 0u; i < Resolution / 2u; ++i)
	{
		Math::SSinCos const root{ Math::GetSinCos(Math::TwoPi * static_cast<float>(i) / static_cast<float>(Resolution)) };
		m_roots[i] = Math::Vec2{ root.cosine, root.sine };
	}

	for (SGrid* const pGrid : { &m_heights, &m_shifts, &m_scratch })
	{
		pGrid->real.resize(NumPlaces);
		pGrid->imaginary.resize(NumPlaces);
	}

	for (std::vector<Math::Vec4>& spline : m_splines)
	{
		spline.resize(NumPlaces);
	}

	SetSea(waves, wind);
}

//////////////////////////////////////////////////////////////////////////
void CWaveField::Terminate()
{
	m_pairs         = {};
	m_splines       = {};
	m_roots         = {};
	m_heights       = {};
	m_shifts        = {};
	m_scratch       = {};
}

//////////////////////////////////////////////////////////////////////////
void CWaveField::SetSea(SWaves const& waves, Wind::SWind const& wind)
{
	TGE_ASSERT(!m_roots.empty(), "SetSea before Initialize");

	std::vector<SWave> grid(NumPlaces);
	m_choppiness = waves.choppiness;
	m_shallows   = DescribeShallows(waves, wind);

	for (uint32_t band = 0u; band < NumFieldBands; ++band)
	{
		BuildBand(waves, wind, band, Resolution, grid);
		m_pairs[band].clear();

		for (uint32_t row = 0u; row < Resolution; ++row)
		{
			for (uint32_t column = 0u; column < Resolution; ++column)
			{
				uint32_t const index{ row * Resolution + column };
				uint32_t const opposite{ GetOpposite(row) * Resolution + GetOpposite(column) };

				if (index < opposite && grid[index].numTurns != 0u)
				{
					Math::IVec2 const waveIndex{ GetWaveIndex(column, Resolution), GetWaveIndex(row, Resolution) };
					Math::Vec2 const  waveVector{ waveIndex };
					float const       gain{ 1.0f / (GetSplineShare(waveIndex.x) * GetSplineShare(waveIndex.y)) };

					// Turned over, as Transform takes a row for each wave number along X.
					m_pairs[band].push_back(SWavePair{ .index             = column * Resolution + row,
						                               .opposite          = GetOpposite(column) * Resolution + GetOpposite(row),
						                               .numTurns          = grid[index].numTurns,
						                               .amplitude         = gain * Math::Vec2{ grid[index].real, grid[index].imaginary },
						                               .oppositeAmplitude = gain * Math::Vec2{ grid[opposite].real, grid[opposite].imaginary },
						                               .direction         = waveVector / Math::Sqrt(waveVector.x * waveVector.x + waveVector.y * waveVector.y) });
				}
			}
		}
	}

	Evaluate();
}

//////////////////////////////////////////////////////////////////////////
void CWaveField::SetTime(double const seconds)
{
	m_loopFraction = GetLoopFraction(seconds);
	Evaluate();
}

//////////////////////////////////////////////////////////////////////////
float CWaveField::GetHeight(Math::Vec2 const& place) const
{
	return FindHeight(place, Whole);
}

//////////////////////////////////////////////////////////////////////////
float CWaveField::GetHeight(Math::Vec2 const& place, float const depth) const
{
	return FindHeight(place, GetShoal(depth).shares);
}

//////////////////////////////////////////////////////////////////////////
Math::Vec3 CWaveField::GetDisplacement(Math::Vec2 const& restingPlace) const
{
	return Math::Vec3{ SumBands(restingPlace, Whole) };
}

//////////////////////////////////////////////////////////////////////////
Math::Vec3 CWaveField::GetDisplacement(Math::Vec2 const& restingPlace, float const depth) const
{
	return Math::Vec3{ SumBands(restingPlace, GetShoal(depth).shares) };
}

//////////////////////////////////////////////////////////////////////////
float CWaveField::FindHeight(Math::Vec2 const& place, TShares const& shares) const
{
	return SumBands(FindRestingPlace(place, shares), shares).y;
}

//////////////////////////////////////////////////////////////////////////
Math::Vec2 CWaveField::FindRestingPlace(Math::Vec2 const& place, float const depth) const
{
	return FindRestingPlace(place, GetShoal(depth).shares);
}

//////////////////////////////////////////////////////////////////////////
Math::Vec2 CWaveField::FindRestingPlace(Math::Vec2 const& place, TShares const& shares) const
{
	// From where its shift ends here.
	Math::Vec2 restingPlace{ place };

	for (uint32_t round = 0u; round < NumSearchRounds; ++round)
	{
		Math::Vec4 const displacement{ SumBands(restingPlace, shares) };
		restingPlace = place - Math::Vec2{ displacement.x, displacement.z };
	}

	return restingPlace;
}

//////////////////////////////////////////////////////////////////////////
Math::Vec4 CWaveField::SumBands(Math::Vec2 const& restingPlace, TShares const& shares) const
{
	TGE_ASSERT(!m_roots.empty(), "A sea asked before Initialize");

	// The fourth is of no use but that a compiler takes all four at once: of three it makes a pair and one by itself.
	std::array<float, 4> sum{};

	for (uint32_t band = 0u; band < NumFieldBands; ++band)
	{
		Math::Vec2 const  position{ restingPlace * (static_cast<float>(Resolution) / BandSizes[band]) };
		Math::IVec2 const corner{ FindFloor(position.x), FindFloor(position.y) };
		Math::Vec4 const  weightsX{ GetSplineWeights(position.x - static_cast<float>(corner.x)) };
		Math::Vec4 const  weightsZ{ shares[band] * GetSplineWeights(position.y - static_cast<float>(corner.y)) };
		Math::UVec2 const first{ corner - 1 };  // wraps below 0, as the patch does: its size divides 2^32

		// Each row by itself: in one sum of all, each term would wait for the one before.
		for (uint32_t row = 0u; row < 4u; ++row)
		{
			Math::Vec4 const* const pRow{ &m_splines[band][static_cast<size_t>((first.y + row) % Resolution) * Resolution] };
			float const* const      pA{ &pRow[first.x % Resolution].x };
			float const* const      pB{ &pRow[(first.x + 1u) % Resolution].x };
			float const* const      pC{ &pRow[(first.x + 2u) % Resolution].x };
			float const* const      pD{ &pRow[(first.x + 3u) % Resolution].x };
			float const             weightZ{ weightsZ[row] };

			for (uint32_t i = 0u; i < 4u; ++i)
			{
				sum[i] += weightZ * ((weightsX.x * pA[i] + weightsX.y * pB[i]) + (weightsX.z * pC[i] + weightsX.w * pD[i]));
			}
		}
	}

	return Math::Vec4{ sum[0], sum[1], sum[2], sum[3] };
}

//////////////////////////////////////////////////////////////////////////
void CWaveField::Evaluate()
{
	for (uint32_t band = 0u; band < NumFieldBands; ++band)
	{
		EvaluateBand(band);
	}
}

//////////////////////////////////////////////////////////////////////////
void CWaveField::EvaluateBand(uint32_t const band)
{
	for (SGrid* const pGrid : { &m_heights, &m_shifts })
	{
		pGrid->real.assign(NumPlaces, 0.0f);
		pGrid->imaginary.assign(NumPlaces, 0.0f);
	}

	for (SWavePair const& pair : m_pairs[band])
	{
		Math::SSinCos const turn{ Math::GetSinCos(static_cast<float>(pair.numTurns * m_loopFraction) * (Math::TwoPi * 0x1p-32f)) };
		float const         real{ (pair.amplitude.x + pair.oppositeAmplitude.x) * turn.cosine + (pair.amplitude.y + pair.oppositeAmplitude.y) * turn.sine };
		float const         imaginary{ (pair.amplitude.y - pair.oppositeAmplitude.y) * turn.cosine + (pair.oppositeAmplitude.x - pair.amplitude.x) * turn.sine };

		m_heights.real[pair.index]         = real;
		m_heights.imaginary[pair.index]    = imaginary;
		m_heights.real[pair.opposite]      = real;
		m_heights.imaginary[pair.opposite] = -imaginary;

		// The shifts along X and Z are real, so one transform carries both: X's as its real part, Z's as its imaginary one.
		Math::Vec2 const direction{ m_choppiness * pair.direction };

		m_shifts.real[pair.index]         = -real * direction.y - imaginary * direction.x;
		m_shifts.imaginary[pair.index]    = real * direction.x - imaginary * direction.y;
		m_shifts.real[pair.opposite]      = real * direction.y - imaginary * direction.x;
		m_shifts.imaginary[pair.opposite] = -real * direction.x - imaginary * direction.y;
	}

	Transform(m_heights);
	Transform(m_shifts);

	for (uint32_t i = 0u; i < NumPlaces; ++i)
	{
		m_splines[band][i] = Math::Vec4{ m_shifts.real[i], m_heights.real[i], m_shifts.imaginary[i], 0.0f };
	}
}

//////////////////////////////////////////////////////////////////////////
void CWaveField::Transform(SGrid& grid)
{
	TransformRows(grid);

	for (uint32_t row = 0u; row < Resolution; ++row)
	{
		for (uint32_t column = 0u; column < Resolution; ++column)
		{
			m_scratch.real[column * Resolution + row]      = grid.real[row * Resolution + column];
			m_scratch.imaginary[column * Resolution + row] = grid.imaginary[row * Resolution + column];
		}
	}

	std::swap(grid, m_scratch);
	TransformRows(grid);
}

// Stockham's transform of every column at once, whole rows at a time so that the compiler makes vectors of it.
//////////////////////////////////////////////////////////////////////////
void CWaveField::TransformRows(SGrid& grid)
{
	uint32_t stride{ 1u };

	for (uint32_t half = Resolution / 2u; half > 0u; half /= 2u)
	{
		for (uint32_t i = 0u; i < half; ++i)
		{
			Math::Vec2 const root{ m_roots[i * stride] };

			for (uint32_t j = 0u; j < stride; ++j)
			{
				float const* const pFirstReal{ &grid.real[static_cast<size_t>(j + stride * i) * Resolution] };
				float const* const pFirstImaginary{ &grid.imaginary[static_cast<size_t>(j + stride * i) * Resolution] };
				float const* const pSecondReal{ &grid.real[static_cast<size_t>(j + stride * (i + half)) * Resolution] };
				float const* const pSecondImaginary{ &grid.imaginary[static_cast<size_t>(j + stride * (i + half)) * Resolution] };
				float* const       pSumReal{ &m_scratch.real[static_cast<size_t>(j + stride * 2u * i) * Resolution] };
				float* const       pSumImaginary{ &m_scratch.imaginary[static_cast<size_t>(j + stride * 2u * i) * Resolution] };
				float* const       pTurnedReal{ &m_scratch.real[static_cast<size_t>(j + stride * (2u * i + 1u)) * Resolution] };
				float* const       pTurnedImaginary{ &m_scratch.imaginary[static_cast<size_t>(j + stride * (2u * i + 1u)) * Resolution] };

				for (uint32_t column = 0u; column < Resolution; ++column)
				{
					float const real{ pFirstReal[column] - pSecondReal[column] };
					float const imaginary{ pFirstImaginary[column] - pSecondImaginary[column] };

					pSumReal[column]         = pFirstReal[column] + pSecondReal[column];
					pSumImaginary[column]    = pFirstImaginary[column] + pSecondImaginary[column];
					pTurnedReal[column]      = real * root.x - imaginary * root.y;
					pTurnedImaginary[column] = real * root.y + imaginary * root.x;
				}
			}
		}

		std::swap(grid, m_scratch);
		stride *= 2u;
	}
}
} // namespace Tge::Water
