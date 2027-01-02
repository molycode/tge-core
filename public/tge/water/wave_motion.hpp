#pragma once

#include <tge/math/types.hpp>
#include <tge/non_copyable.hpp>
#include <tge/threading/job_group.hpp>
#include <tge/water/wave_field.hpp>

#include <array>
#include <cstdint>

namespace Tge
{
namespace Wind
{
struct SWind;
} // namespace Wind

namespace Water
{
struct SWaves;

// The water that stands at a place.
struct SWaterMotion final
{
	float      height{ 0.0f };    // m above the sea's level
	Math::Vec3 velocity{ 0.0f };  // m/s, over the last step
};

// How high a sea stands and how fast its water goes, for who steps through time. To work the waves out takes most of a millisecond, so while a step is asked about a job makes those of the next one, and nobody
// waits for them but after a jump in time. What is answered is the same to the bit either way.
class CWaveMotion final : SNoCopyNoMove
{
public:

	CWaveMotion() = default;

	void Initialize(SWaves const& waves, Wind::SWind const& wind);
	void Terminate();  // never left out: a job may still be writing here

	void SetSea(SWaves const& waves, Wind::SWind const& wind);

	// The end of a step and its length. While nobody asks.
	void SetTime(double seconds, float stepSeconds);

	// m above the sea's level: as good as none of its waves is higher, at whatever time.
	float GetCrest() const { return m_crest; }

	// Places are (x, z) in m, where the water is so deep, m. Any number of threads may ask at once.
	SWaterMotion GetMotion(Math::Vec2 const& place, float depth) const;

private:

	struct SMoment final
	{
		CWaveField field;
		uint32_t   loopFraction{ 0u };
		bool       isSet{ false };
	};

	uint32_t FindMoment(uint32_t loopFraction) const;
	void     MakeMoment(uint32_t moment, double seconds, uint32_t loopFraction);
	void     MeasureCrest();

	std::array<SMoment, 3u> m_moments;  // a step's beginning and its end, and the one ahead
	uint32_t                m_before{ 0u };
	uint32_t                m_now{ 1u };
	float                   m_perSecond{ 0.0f };
	float                   m_crest{ 0.0f };

	// The last member, as its job writes to the others.
	Threading::CJobGroup m_ahead{ Threading::CJobGroup::SOfItsOwn{} };
};
} // namespace Water
} // namespace Tge
