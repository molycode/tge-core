#pragma once

#include <tge/reflection/assign.hpp>
#include <tge/reflection/get_type_info.hpp>
#include <tge/reflection/raw_value.hpp>
#include <tge/reflection/type_info.hpp>
#include <tge/reflection/value.hpp>

#include <tge/math/types.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <limits>
#include <random>
#include <string>
#include <string_view>

namespace Tge::Testing
{
using TRandom = std::mt19937_64;

namespace Impl
{
constexpr size_t   MostElements{ 3u };
constexpr uint32_t MostTrials{ 32u };
constexpr uint32_t MostLevels{ 3u };  // of lists in one another, which a type that holds itself has no end of

//////////////////////////////////////////////////////////////////////////
inline size_t TakeUpTo(TRandom& random, size_t const most)
{
	return std::uniform_int_distribution<size_t>{ 0u, most }(random);
}

//////////////////////////////////////////////////////////////////////////
// Within the field's range: round numbers, ones of many digits and ones near nothing.
inline float MakeNumber(Reflection::SFieldMeta const& meta, TRandom& random)
{
	constexpr double Widest{ 1.0e6 };

	double const least{ std::isfinite(meta.min) ? meta.min : std::max(-Widest, std::isfinite(meta.max) ? (meta.max - Widest) : -Widest) };
	double const most{ std::isfinite(meta.max) ? meta.max : (least + Widest) };
	double       number{ least + ((most - least) * std::uniform_real_distribution<double>{ 0.001, 0.999 }(random)) };
	size_t const kind{ TakeUpTo(random, 3u) };

	if ((kind == 0u) && (std::round(number) > least) && (std::round(number) < most))
	{
		number = std::round(number);
	}
	else if ((kind == 1u) && (least < 1.0e-20) && (most > 1.0e-20))
	{
		number = 1.2345e-20;
	}

	return static_cast<float>(number);
}

//////////////////////////////////////////////////////////////////////////
// Within the field's range, and mostly within a hundred of its least, or up to what the type holds.
inline uint64_t MakeWhole(Reflection::SFieldMeta const& meta, TRandom& random, uint64_t const typesMost)
{
	uint64_t const least{ (meta.min > 0.0) ? static_cast<uint64_t>(std::ceil(meta.min)) + (meta.isMinOutside ? 1u : 0u) : 0u };
	uint64_t const most{ std::min(typesMost, std::isfinite(meta.max) ? static_cast<uint64_t>(meta.max) - (meta.isMaxOutside ? 1u : 0u) : typesMost) };
	uint64_t const span{ (TakeUpTo(random, 3u) > 0u) ? std::min<uint64_t>(most - least, 100u) : (most - least) };

	return least + (random() % (span + 1u));
}

//////////////////////////////////////////////////////////////////////////
// With what a file has to escape and what takes several bytes, where it names no file.
inline std::string MakeText(Reflection::SFieldMeta const& meta, TRandom& random)
{
	constexpr std::string_view Pieces[]{ "a", "stone", "ü", "€", "\U0001F30A", " ", "7", "_", "\"", "\\", "\n", "\t", "/", "\x01" };
	constexpr size_t           NumOfNames{ 8u };

	std::string  text{ "t" };
	size_t const numPieces{ TakeUpTo(random, 5u) };

	for (size_t piece{ 0u }; piece < numPieces; ++piece)
	{
		text += Pieces[TakeUpTo(random, (meta.isFileName ? NumOfNames : std::size(Pieces)) - 1u)];
	}

	return text;
}

//////////////////////////////////////////////////////////////////////////
// The range that keeps to both.
inline Reflection::SFieldMeta Narrow(Reflection::SFieldMeta meta, Reflection::SFieldMeta const& other)
{
	meta.isMinOutside = (other.min == meta.min) ? (meta.isMinOutside || other.isMinOutside) : ((other.min > meta.min) ? other.isMinOutside : meta.isMinOutside);
	meta.isMaxOutside = (other.max == meta.max) ? (meta.isMaxOutside || other.isMaxOutside) : ((other.max < meta.max) ? other.isMaxOutside : meta.isMaxOutside);
	meta.min          = std::max(meta.min, other.min);
	meta.max          = std::min(meta.max, other.max);

	return meta;
}
} // namespace Impl

// Fills a value at its default with what a file can hold, by its type's description: each saved field within its range, each optional and list there or not.
inline void MakeRandom(Reflection::STypeInfo const& type, Reflection::SFieldMeta const& meta, void* const pValue, TRandom& random,
                       uint32_t const level = 0u)
{
	using Reflection::EKind;

	switch (type.kind)
	{
		case EKind::Bool:
		{
			*static_cast<bool*>(pValue) = Impl::TakeUpTo(random, 1u) == 1u;
			break;
		}
		case EKind::UInt8:
		{
			*static_cast<uint8_t*>(pValue) = static_cast<uint8_t>(Impl::MakeWhole(meta, random, 255u));
			break;
		}
		case EKind::Int32:
		{
			*static_cast<int32_t*>(pValue) = static_cast<int32_t>(random());
			break;
		}
		case EKind::UInt32:
		{
			*static_cast<uint32_t*>(pValue) = static_cast<uint32_t>(Impl::MakeWhole(meta, random, std::numeric_limits<uint32_t>::max()));
			break;
		}
		case EKind::Float:
		{
			*static_cast<float*>(pValue) = (meta.isInfiniteTaken && (Impl::TakeUpTo(random, 1u) == 1u)) ? std::numeric_limits<float>::infinity()
				                                                                                        : Impl::MakeNumber(meta, random);
			break;
		}
		case EKind::Vec2:
		{
			*static_cast<Math::Vec2*>(pValue) = Math::Vec2{ Impl::MakeNumber(meta, random), Impl::MakeNumber(meta, random) };
			break;
		}
		case EKind::Vec3:
		{
			*static_cast<Math::Vec3*>(pValue) = Math::Vec3{ Impl::MakeNumber(meta, random), Impl::MakeNumber(meta, random), Impl::MakeNumber(meta, random) };
			break;
		}
		case EKind::Vec4:
		{
			*static_cast<Math::Vec4*>(pValue) = Math::Vec4{ Impl::MakeNumber(meta, random), Impl::MakeNumber(meta, random), Impl::MakeNumber(meta, random),
				                                            Impl::MakeNumber(meta, random) };
			break;
		}
		case EKind::Quat:
		{
			Math::Quat& quat{ *static_cast<Math::Quat*>(pValue) };

			quat.x = Impl::MakeNumber(meta, random);
			quat.y = Impl::MakeNumber(meta, random);
			quat.z = Impl::MakeNumber(meta, random);
			quat.w = Impl::MakeNumber(meta, random);
			break;
		}
		case EKind::Text:
		{
			*static_cast<std::string*>(pValue) = Impl::MakeText(meta, random);
			break;
		}
		case EKind::Raw:
		{
			// Its keys sorted and on one line, as it is held.
			*static_cast<Reflection::SRawValue*>(pValue) = Reflection::SRawValue{ std::format(R"({{ "count": {}, "of": [ {{ "named": "{}" }} ] }})", Impl::TakeUpTo(random, 9'999u),
				                                                          Impl::TakeUpTo(random, 9'999u)) };
			break;
		}
		case EKind::Coded:
		{
			// The one there is: a GUID.
			constexpr std::string_view Digits{ "0123456789abcdef" };

			std::string text{};

			for (size_t digit{ 0u }; digit < 32u; ++digit)
			{
				text += Digits[Impl::TakeUpTo(random, 15u)];
			}

			type.pCoded->fromText(text, pValue);
			break;
		}
		case EKind::Enum:
		{
			type.pEnum->setNumber(pValue, type.pEnum->values[Impl::TakeUpTo(random, type.pEnum->values.size() - 1u)].number);
			break;
		}
		case EKind::Optional:
		{
			if (Impl::TakeUpTo(random, 3u) > 0u)
			{
				MakeRandom(*type.pOptional->pHeld, meta, type.pOptional->emplace(pValue), random, level);
			}

			break;
		}
		case EKind::List:
		{
			size_t const numElements{ (level < Impl::MostLevels) ? Impl::TakeUpTo(random, Impl::MostElements) : 0u };

			type.pList->clear(pValue);

			for (size_t element{ 0u }; element < numElements; ++element)
			{
				MakeRandom(type.pList->getElementType(), meta, type.pList->append(pValue), random, level + 1u);
			}

			break;
		}
		case EKind::Row:
		case EKind::Object:
		{
			// Few values keep to a rule between fields by chance, and nearly every type's defaults do.
			bool isRight{ false };

			for (uint32_t trial{ 0u }; (trial < Impl::MostTrials) && !isRight; ++trial)
			{
				for (Reflection::SFieldInfo const& field : type.fields)
				{
					if (field.meta.isSaved && ((field.meta.stated == Reflection::EStated::Required) || (Impl::TakeUpTo(random, 3u) > 0u)))
					{
						MakeRandom(*field.pType, (type.kind == EKind::Row) ? Impl::Narrow(field.meta, meta) : field.meta, GetFieldValue(field, pValue), random, level);
					}
				}

				isRight = (type.getFault == nullptr) || type.getFault(pValue).empty();
			}

			if (!isRight)
			{
				Reflection::Assign(type, pValue, Reflection::GetDefault(type));
			}

			break;
		}
		case EKind::StandIn:
		{
			Reflection::CValue const standInValue{ *type.pStandIn->pType };

			MakeRandom(*type.pStandIn->pType, meta, standInValue.Get(), random, level);
			type.pStandIn->fromStandIn(standInValue.Get(), pValue);
			break;
		}
	}
}

//////////////////////////////////////////////////////////////////////////
template <typename T>
T MakeRandom(TRandom& random)
{
	T value{};

	MakeRandom(Reflection::GetTypeInfo<T>(), Reflection::SFieldMeta{}, &value, random);

	return value;
}
} // namespace Tge::Testing
