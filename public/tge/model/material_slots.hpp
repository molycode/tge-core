#pragma once

#include <tge/material/texture_slot.hpp>
#include <tge/material/texture_transform.hpp>
#include <tge/model/model_data.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace Tge::Model
{
// The members of a material that name a slot's texture and transform it.
struct SMaterialSlot final
{
	Material::ETextureSlot                       slot{};
	uint32_t SMaterialData::*                    textureIndex{ nullptr };
	Material::STextureTransform SMaterialData::* transform{ nullptr };
};

// By ETextureSlot.
inline constexpr std::array<SMaterialSlot, Material::NumTextureSlots> MaterialSlots{ {
	{ Material::ETextureSlot::BaseColor,                &SMaterialData::baseColorTextureIndex,                &SMaterialData::baseColorTransform },
	{ Material::ETextureSlot::Normal,                   &SMaterialData::normalTextureIndex,                   &SMaterialData::normalTransform },
	{ Material::ETextureSlot::Emissive,                 &SMaterialData::emissiveTextureIndex,                 &SMaterialData::emissiveTransform },
	{ Material::ETextureSlot::MetallicRoughness,        &SMaterialData::metallicRoughnessTextureIndex,        &SMaterialData::metallicRoughnessTransform },
	{ Material::ETextureSlot::Occlusion,                &SMaterialData::occlusionTextureIndex,                &SMaterialData::occlusionTransform },
	{ Material::ETextureSlot::SpecularColor,            &SMaterialData::specularColorTextureIndex,            &SMaterialData::specularColorTransform },
	{ Material::ETextureSlot::Anisotropy,               &SMaterialData::anisotropyTextureIndex,               &SMaterialData::anisotropyTransform },
	{ Material::ETextureSlot::Transmission,             &SMaterialData::transmissionTextureIndex,             &SMaterialData::transmissionTransform },
	{ Material::ETextureSlot::Iridescence,              &SMaterialData::iridescenceTextureIndex,              &SMaterialData::iridescenceTransform },
	{ Material::ETextureSlot::IridescenceThickness,     &SMaterialData::iridescenceThicknessTextureIndex,     &SMaterialData::iridescenceThicknessTransform },
	{ Material::ETextureSlot::Clearcoat,                &SMaterialData::clearcoatTextureIndex,                &SMaterialData::clearcoatTransform },
	{ Material::ETextureSlot::ClearcoatRoughness,       &SMaterialData::clearcoatRoughnessTextureIndex,       &SMaterialData::clearcoatRoughnessTransform },
	{ Material::ETextureSlot::SheenColor,               &SMaterialData::sheenColorTextureIndex,               &SMaterialData::sheenColorTransform },
	{ Material::ETextureSlot::SheenRoughness,           &SMaterialData::sheenRoughnessTextureIndex,           &SMaterialData::sheenRoughnessTransform },
	{ Material::ETextureSlot::ClearcoatNormal,          &SMaterialData::clearcoatNormalTextureIndex,          &SMaterialData::clearcoatNormalTransform },
	{ Material::ETextureSlot::Thickness,                &SMaterialData::thicknessTextureIndex,                &SMaterialData::thicknessTransform },
	{ Material::ETextureSlot::Specular,                 &SMaterialData::specularTextureIndex,                 &SMaterialData::specularTransform },
	{ Material::ETextureSlot::DiffuseTransmission,      &SMaterialData::diffuseTransmissionTextureIndex,      &SMaterialData::diffuseTransmissionTransform },
	{ Material::ETextureSlot::DiffuseTransmissionColor, &SMaterialData::diffuseTransmissionColorTextureIndex, &SMaterialData::diffuseTransmissionColorTransform },
	{ Material::ETextureSlot::Height,                   &SMaterialData::heightTextureIndex,                   &SMaterialData::heightTransform },
} };

namespace Impl
{
consteval bool IsEachSlotAtItsIndex()
{
	bool isAtIndex{ true };

	for (size_t index{ 0u }; index < MaterialSlots.size(); ++index)
	{
		isAtIndex = isAtIndex && (static_cast<size_t>(MaterialSlots[index].slot) == index);
	}

	return isAtIndex;
}

consteval bool IsEachMemberNamedOnce()
{
	bool isOnce{ true };

	for (size_t first{ 0u }; first < MaterialSlots.size(); ++first)
	{
		for (size_t second{ first + 1u }; second < MaterialSlots.size(); ++second)
		{
			isOnce = isOnce && (MaterialSlots[first].textureIndex != MaterialSlots[second].textureIndex)
			         && (MaterialSlots[first].transform != MaterialSlots[second].transform);
		}
	}

	return isOnce;
}
} // namespace Impl

static_assert(Impl::IsEachSlotAtItsIndex(), "MaterialSlots is indexed by ETextureSlot");
static_assert(Impl::IsEachMemberNamedOnce(), "Two slots of MaterialSlots name one member");
} // namespace Tge::Model
