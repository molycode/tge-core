#pragma once

#include <tge/material/alpha_mode.hpp>
#include <tge/material/material_properties.hpp>
#include <tge/material/texture_transform.hpp>
#include <tge/reflection/description.hpp>

#include <array>
#include <string_view>
#include <tuple>
#include <utility>

namespace Tge::Reflection
{
template <>
struct SDescription<Material::EAlphaMode> final
{
	static constexpr std::string_view name{ "alpha mode" };
	static constexpr std::array       names{ std::pair{ std::string_view{ "opaque" }, Material::EAlphaMode::Opaque },
		                                     std::pair{ std::string_view{ "mask" }, Material::EAlphaMode::Mask },
		                                     std::pair{ std::string_view{ "blend" }, Material::EAlphaMode::Blend } };
};

template <>
struct SDescription<Material::STextureTransform> final
{
	static constexpr std::string_view name{ "texture transform" };
	static constexpr std::tuple       fields{
		SField{ "scale", &Material::STextureTransform::scale },
		SField{ "offset", &Material::STextureTransform::offset },
		SField{ "rotation", &Material::STextureTransform::rotation, { .unit = "rad" } },
		SField{ "texCoord", &Material::STextureTransform::texCoord },
	};
};

// By the names a material's own file gives its values. What is not saved is the loader's to say of the asset, or an instance's.
template <>
struct SDescription<Material::SMaterialProperties> final
{
	using SProperties = Material::SMaterialProperties;

	static constexpr std::string_view name{ "material" };
	static constexpr std::tuple       fields{
		SField{ "baseColor", &SProperties::baseColorFactor, { .isColor = true } },
		SField{ "emissive.factor", &SProperties::emissiveFactor, { .isColor = true } },
		SField{ "metallic", &SProperties::metallicFactor },
		SField{ "roughness", &SProperties::roughnessFactor },
		SField{ "normalScale", &SProperties::normalScale },
		SField{ "occlusionStrength", &SProperties::occlusionStrength },
		SField{ "specular.factor", &SProperties::specularFactor },
		SField{ "specular.colorFactor", &SProperties::specularColorFactor, { .isColor = true } },
		SField{ "alpha.mode", &SProperties::alphaMode },
		SField{ "alpha.cutoff", &SProperties::alphaCutoff },
		SField{ "doubleSided", &SProperties::doubleSided },
		SField{ "unlit", &SProperties::isUnlit },
		SField{ "hasVertexNormals", &SProperties::hasVertexNormals, { .isSaved = false } },
		SField{ "emissiveIndirect", &SProperties::emissiveIndirect, { .isSaved = false } },
		SField{ "emissive.strength", &SProperties::emissiveStrength },
		SField{ "ior", &SProperties::ior },
		SField{ "transmission.factor", &SProperties::transmissionFactor },
		SField{ "diffuseTransmission.factor", &SProperties::diffuseTransmissionFactor },
		SField{ "diffuseTransmission.colorFactor", &SProperties::diffuseTransmissionColorFactor, { .isColor = true } },
		SField{ "clearcoat.factor", &SProperties::clearcoatFactor },
		SField{ "clearcoat.roughness", &SProperties::clearcoatRoughnessFactor },
		SField{ "clearcoat.normalScale", &SProperties::clearcoatNormalScale },
		SField{ "sheen.colorFactor", &SProperties::sheenColorFactor, { .isColor = true } },
		SField{ "sheen.roughness", &SProperties::sheenRoughnessFactor },
		SField{ "anisotropy.strength", &SProperties::anisotropyStrength },
		SField{ "anisotropy.rotation", &SProperties::anisotropyRotation, { .unit = "rad" } },
		SField{ "volume.thickness", &SProperties::thicknessFactor, { .unit = "m" } },
		SField{ "volume.attenuationDistance", &SProperties::attenuationDistance, { .unit = "m", .isInfiniteTaken = true } },
		SField{ "volume.attenuationColor", &SProperties::attenuationColor, { .isColor = true } },
		SField{ "volume.multiscatterColor", &SProperties::multiscatterColor, { .isColor = true } },
		SField{ "volume.scatterAnisotropy", &SProperties::scatterAnisotropy },
		SField{ "dispersion", &SProperties::dispersion },
		SField{ "iridescence.factor", &SProperties::iridescenceFactor },
		SField{ "iridescence.ior", &SProperties::iridescenceIor },
		SField{ "iridescence.thicknessMinimum", &SProperties::iridescenceThicknessMinimum, { .unit = "nm" } },
		SField{ "iridescence.thicknessMaximum", &SProperties::iridescenceThicknessMaximum, { .unit = "nm" } },
		SField{ "height.scale", &SProperties::heightScale, { .unit = "m" } },
		SField{ "sway.height", &SProperties::swayHeight },
		SField{ "sway.bend", &SProperties::swayBend },
		SField{ "sway.branches", &SProperties::swayBranches },
		SField{ "sway.flutter", &SProperties::swayFlutter },
		SField{ "pointSize", &SProperties::pointSize, { .unit = "px", .isSaved = false } },
	};
};
} // namespace Tge::Reflection
