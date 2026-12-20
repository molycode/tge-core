#pragma once

#include <tge/model/model_data.hpp>

#include <cstdint>

namespace Tge::Model
{
// VkFormat numbers, as a KTX2 file's header stores them.
inline constexpr uint32_t VkFormatBc4Unorm{ 139u };
inline constexpr uint32_t VkFormatBc7Unorm{ 145u };
inline constexpr uint32_t VkFormatBc7Srgb{ 146u };
inline constexpr uint32_t VkFormatAstc4x4Unorm{ 157u };
inline constexpr uint32_t VkFormatAstc4x4Srgb{ 158u };

// A block format by its blocks; None for an uncompressed one, whose loader reads R8 or RGBA8 and refuses the rest.
constexpr ETextureCompression CompressionOfKtx2Format(uint32_t const vkFormat)
{
	ETextureCompression compression{ ETextureCompression::None };

	if (vkFormat == VkFormatBc7Unorm || vkFormat == VkFormatBc7Srgb)
	{
		compression = ETextureCompression::BC7;
	}
	else if (vkFormat == VkFormatAstc4x4Unorm || vkFormat == VkFormatAstc4x4Srgb)
	{
		compression = ETextureCompression::ASTC4x4;
	}
	else if (vkFormat == VkFormatBc4Unorm)
	{
		compression = ETextureCompression::BC4;
	}

	return compression;
}
} // namespace Tge::Model
