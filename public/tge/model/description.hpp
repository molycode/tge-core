#pragma once

#include <tge/model/model_data.hpp>
#include <tge/reflection/description.hpp>

#include <array>
#include <string_view>
#include <tuple>
#include <utility>

// What a file says of a model's textures. The model itself is no description's: a loader makes it of files that others define.
namespace Tge::Reflection
{
template <>
struct SDescription<Model::ETextureFilter> final
{
	static constexpr std::string_view name{ "texture filter" };
	static constexpr std::array       names{
		std::pair{ std::string_view{ "nearest" }, Model::ETextureFilter::Nearest },
		std::pair{ std::string_view{ "linear" }, Model::ETextureFilter::Linear },
		std::pair{ std::string_view{ "nearestMipmapNearest" }, Model::ETextureFilter::NearestMipmapNearest },
		std::pair{ std::string_view{ "linearMipmapNearest" }, Model::ETextureFilter::LinearMipmapNearest },
		std::pair{ std::string_view{ "nearestMipmapLinear" }, Model::ETextureFilter::NearestMipmapLinear },
		std::pair{ std::string_view{ "linearMipmapLinear" }, Model::ETextureFilter::LinearMipmapLinear },
	};
};

template <>
struct SDescription<Model::ETextureWrap> final
{
	static constexpr std::string_view name{ "texture wrap" };
	static constexpr std::array       names{
		std::pair{ std::string_view{ "repeat" }, Model::ETextureWrap::Repeat },
		std::pair{ std::string_view{ "clampToEdge" }, Model::ETextureWrap::ClampToEdge },
		std::pair{ std::string_view{ "mirroredRepeat" }, Model::ETextureWrap::MirroredRepeat },
	};
};

template <>
struct SDescription<Model::SSamplerSettings> final
{
	static constexpr std::string_view name{ "sampler" };
	static constexpr std::tuple       fields{
		SField{ "minFilter", &Model::SSamplerSettings::minFilter },
		SField{ "magFilter", &Model::SSamplerSettings::magFilter },
		SField{ "wrapS", &Model::SSamplerSettings::wrapS },
		SField{ "wrapT", &Model::SSamplerSettings::wrapT },
	};
};
} // namespace Tge::Reflection
