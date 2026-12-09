#include <gtest/gtest.h>
#include <tge/model/ktx2_format.hpp>

using Tge::Model::CompressionOfKtx2Format;
using Tge::Model::ETextureCompression;

//////////////////////////////////////////////////////////////////////////
TEST(Ktx2FormatTest, Bc7IsBc7InEitherColourSpace)
{
	EXPECT_EQ(CompressionOfKtx2Format(Tge::Model::VkFormatBc7Unorm), ETextureCompression::BC7);
	EXPECT_EQ(CompressionOfKtx2Format(Tge::Model::VkFormatBc7Srgb), ETextureCompression::BC7);
}

//////////////////////////////////////////////////////////////////////////
TEST(Ktx2FormatTest, Astc4x4IsAstc4x4InEitherColourSpace)
{
	EXPECT_EQ(CompressionOfKtx2Format(Tge::Model::VkFormatAstc4x4Unorm), ETextureCompression::ASTC4x4);
	EXPECT_EQ(CompressionOfKtx2Format(Tge::Model::VkFormatAstc4x4Srgb), ETextureCompression::ASTC4x4);
}

//////////////////////////////////////////////////////////////////////////
TEST(Ktx2FormatTest, Bc4UnormIsBc4)
{
	EXPECT_EQ(CompressionOfKtx2Format(Tge::Model::VkFormatBc4Unorm), ETextureCompression::BC4);
}

//////////////////////////////////////////////////////////////////////////
// RGBA8 in either colour space, a Basis payload's 0, the neighbours ASTC 5x4 and BC6H, and BC4's signed form.
TEST(Ktx2FormatTest, AnyOtherFormatIsReadAsRgba8)
{
	for (uint32_t const vkFormat : { 37u, 43u, 0u, 159u, 144u, 140u })
	{
		EXPECT_EQ(CompressionOfKtx2Format(vkFormat), ETextureCompression::None) << vkFormat;
	}
}
