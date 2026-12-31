#pragma once

#include <tge/exposure/exposure_curve.hpp>
#include <tge/reflection/description.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <tuple>
#include <vector>

namespace Tge::Reflection
{
template <>
struct SDescription<Exposure::SExposureCurveKey> final
{
	static constexpr std::string_view name{ "exposure curve key" };
	static constexpr std::tuple       fields{
		SField{ "ev", &Exposure::SExposureCurveKey::ev100, { .stated = EStated::Required } },
		SField{ "stops", &Exposure::SExposureCurveKey::stops, { .stated = EStated::Required } },
	};
};

template <>
struct SDescription<Exposure::CExposureCurve> final
{
	using TStandIn = std::vector<Exposure::SExposureCurveKey>;

	static constexpr std::string_view name{ "exposure curve of up to 16 keys" };

	static_assert(Exposure::MaxExposureCurveKeys == 16u);

	static TStandIn ToStandIn(Exposure::CExposureCurve const& curve)
	{
		TStandIn keys{};

		for (uint32_t key{ 0u }; key < curve.GetNumKeys(); ++key)
		{
			keys.emplace_back(curve.GetKey(key));
		}

		return keys;
	}

	static bool FromStandIn(TStandIn const& keys, Exposure::CExposureCurve& outCurve)
	{
		Exposure::CExposureCurve curve{};
		bool const               isCurve{ std::ranges::all_of(keys, [&curve](Exposure::SExposureCurveKey const& key) { return curve.AddKey(key.ev100, key.stops); }) };

		if (isCurve)
		{
			outCurve = curve;
		}

		return isCurve;
	}
};
} // namespace Tge::Reflection
