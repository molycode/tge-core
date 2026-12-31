#include <gtest/gtest.h>
#include <tge/exposure/description.hpp>
#include <tge/light/description.hpp>
#include <tge/material/description.hpp>
#include <tge/model/description.hpp>
#include <tge/particles/description.hpp>
#include <tge/probe/description.hpp>
#include <tge/reflection/are_equal.hpp>
#include <tge/json/print.hpp>
#include <tge/serialization/text.hpp>
#include <tge/water/description.hpp>
#include <tge/wind/description.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The defaults of what files hold. A file states only what is not one, so a default that changes here changes every file that relied on it: whoever
// changes one means it for all of them, or adds a step to the formats that hold the type, which writes the old one into older files.
namespace
{
using namespace Tge;

//////////////////////////////////////////////////////////////////////////
// Every saved field, on one line.
template <typename T>
std::string GetDefaults()
{
	constexpr Json::SLayout OneLine{ .indent = "", .indentColumns = 0u, .maxColumns = 100'000u, .isSorted = false };

	std::vector<Serialization::SIssue> issues{};
	Json::CDocument                    document{};
	T const                            value{};
	Json::SNode&                       list{ document.MakeNode(Json::EKind::List) };

	// In a list, as a root is always split.
	AppendChild(list, Serialization::Write(document, value, issues, Serialization::EScope::Everything));

	std::string text{ Json::Print(list, OneLine) };

	return issues.empty() ? text.substr(2u, text.size() - 5u) : issues.front().message;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
TEST(Descriptions, TheDefaultsThatFilesRelyOnAreTheseStill)
{
	EXPECT_EQ(GetDefaults<Light::SLight>(),
	          R"({ "type": "point", "color": [1, 1, 1], "intensity": 1, "range": 0, "innerConeAngle": 0, "outerConeAngle": 0.7853982, "sourceRadius": 0.35, )"
	          R"("halfWidth": 0, "halfHeight": 0, "roll": 0, "specularScale": 1, "volumetricScale": 1, "flicker": { "amount": 0, "rate": 6, "sway": 0 }, )"
	          R"("channels": 1, "castsShadows": true })");
	EXPECT_EQ(GetDefaults<Probe::SAdjustmentVolume>(), R"({ "mode": "exclude", "shape": "box", "halfExtents": [0.5, 0.5, 0.5], "radius": 0.5 })");
	EXPECT_EQ(GetDefaults<Particles::SEmitter>(), R"({ "effect": "", "intensity": 1, "active": true })");
	EXPECT_EQ(GetDefaults<Wind::SWind>(), R"({ "heading": 0, "speed": 5, "gustiness": 0.2 })");
	EXPECT_EQ(GetDefaults<Water::SWaves>(), R"({ "fetch": 100000, "depth": 200, "swell": 0, "choppiness": 1, "seed": 0 })");
	EXPECT_EQ(GetDefaults<Material::STextureTransform>(), R"({ "scale": [1, 1], "offset": [0, 0], "rotation": 0, "texCoord": 0 })");
	EXPECT_EQ(GetDefaults<Model::SSamplerSettings>(), R"({ "minFilter": "linear", "magFilter": "linear", "wrapS": "repeat", "wrapT": "repeat" })");
	EXPECT_EQ(GetDefaults<Material::SMaterialProperties>(),
	          R"({ "baseColor": [1, 1, 1, 1], "emissive": { "factor": [0, 0, 0], "strength": 1 }, "metallic": 1, "roughness": 1, "normalScale": 1, )"
	          R"("occlusionStrength": 1, "specular": { "factor": 1, "colorFactor": [1, 1, 1] }, "alpha": { "mode": "opaque", "cutoff": 0.5 }, )"
	          R"("doubleSided": false, "unlit": false, "ior": 1.5, "transmission": { "factor": 0 }, )"
	          R"("diffuseTransmission": { "factor": 0, "colorFactor": [1, 1, 1] }, "clearcoat": { "factor": 0, "roughness": 0, "normalScale": 1 }, )"
	          R"("sheen": { "colorFactor": [0, 0, 0], "roughness": 0 }, "anisotropy": { "strength": 0, "rotation": 0 }, )"
	          R"("volume": { "thickness": 0, "attenuationDistance": null, "attenuationColor": [1, 1, 1], "multiscatterColor": [0, 0, 0], )"
	          R"("scatterAnisotropy": 0 }, "dispersion": 0, "iridescence": { "factor": 0, "ior": 1.3, "thicknessMinimum": 100, "thicknessMaximum": 400 }, )"
	          R"("height": { "scale": 0 }, "sway": { "height": 0, "bend": 0, "branches": 0, "flutter": 0 } })");
}

//////////////////////////////////////////////////////////////////////////
TEST(Descriptions, AnExposureCurveIsReadAndWrittenAsItsKeys)
{
	std::vector<Serialization::SIssue> issues{};
	Json::CDocument                    document{};
	Exposure::CExposureCurve           curve{};

	EXPECT_TRUE(Serialization::Read(**document.Parse(R"([{ "ev": 4, "stops": -1 }, { "ev": -2, "stops": 0.5 }])"), curve, issues));
	EXPECT_EQ(curve.GetNumKeys(), 2u);
	EXPECT_EQ(curve.Evaluate(1.0f), -0.25f);
	EXPECT_EQ(Json::Print(Serialization::Write(document, curve, issues), Json::FittedLayout),
	          "[\n\t{ \"ev\": -2, \"stops\": 0.5 },\n\t{ \"ev\": 4, \"stops\": -1 }\n]\n");
	EXPECT_TRUE(issues.empty());

	std::string tooMany{ "[" };

	for (uint32_t key{ 0u }; key <= Exposure::MaxExposureCurveKeys; ++key)
	{
		tooMany += std::format("{}{{ \"ev\": {}, \"stops\": 1 }}", (key > 0u) ? ", " : "", key);
	}

	EXPECT_FALSE(Serialization::Read(**document.Parse(tooMany + "]"), curve, issues));
	EXPECT_EQ(curve.GetNumKeys(), 0u);

	// Half a key would bend the curve.
	EXPECT_TRUE(Serialization::Read(**document.Parse(R"([{ "ev": 2, "stops": 1e99 }, { "ev": 3, "stops": 1 }])"), curve, issues));
	EXPECT_EQ(curve.GetNumKeys(), 1u);
}
