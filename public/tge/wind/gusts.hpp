#pragma once

#include <array>
#include <cstdint>

namespace Tge::Wind
{
// A gust is a sum of lattices of random velocities that the wind carries along, each a quarter as wide as the last. A shader that
// tells the same wind mirrors these.
inline constexpr uint32_t                         NumGustSizes{ 3u };
inline constexpr std::array<float, NumGustSizes>  GustSizes{ 64.0f, 16.0f, 4.0f };  // m between a lattice's places
inline constexpr std::array<double, NumGustSizes> GustPaces{ 1.0, 0.9, 0.8 };       // of the wind's: small ones fall behind, so that a gust changes on its way
inline constexpr double                           GustRepeat{ 16384.0 };            // m, of every lattice
} // namespace Tge::Wind
