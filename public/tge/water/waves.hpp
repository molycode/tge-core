#pragma once

#include <cstdint>

namespace Tge::Water
{
// What a sea's waves are made of, beside the wind over it.
struct SWaves final
{
	float    fetch{ 100'000.0f };  // m of open water the wind has blown over
	float    depth{ 200.0f };      // m of the water they rose in
	float    swell{ 0.0f };        // 0 to 1, how far the long waves have drawn together into one heading
	float    choppiness{ 1.0f };   // 0 is round crests, 1 is as water moves
	uint32_t seed{ 0u };

	bool operator==(SWaves const&) const = default;
};
} // namespace Tge::Water
