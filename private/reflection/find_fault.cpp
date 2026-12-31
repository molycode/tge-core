#include <tge/reflection/find_fault.hpp>

#include <tge/math/types.hpp>
#include <tge/reflection/is_file_name.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace Tge::Reflection
{
namespace
{
//////////////////////////////////////////////////////////////////////////
// In the number's own type: the float nearest to 0.1 is over 0.1, and still what a file that states the limit gives.
template <typename T>
std::string FindNumberFault(SFieldMeta const& meta, T const number)
{
	T const     min{ static_cast<T>(meta.min) };
	T const     max{ static_cast<T>(meta.max) };
	std::string fault{};

	if (std::isnan(number) || (std::isinf(number) && !(meta.isInfiniteTaken && (number > T{}))))
	{
		fault = "is not finite";
	}
	else if ((number < min) || (meta.isMinOutside && (number == min)))
	{
		fault = std::format("is {} {}", meta.isMinOutside ? "not over" : "under", meta.min);
	}
	else if ((number > max) || (meta.isMaxOutside && (number == max)))
	{
		fault = std::format("is {} {}", meta.isMaxOutside ? "not under" : "over", meta.max);
	}

	return fault;
}

//////////////////////////////////////////////////////////////////////////
std::string FindNumbersFault(SFieldMeta const& meta, std::span<float const> const numbers)
{
	std::string fault{};

	for (float const number : numbers)
	{
		fault = fault.empty() ? FindNumberFault(meta, number) : fault;
	}

	return fault;
}

//////////////////////////////////////////////////////////////////////////
// The fault of a part, seen from what the part is of.
std::optional<SFault> At(std::string_view const part, std::optional<SFault> fault)
{
	if (fault.has_value())
	{
		fault->path = std::format("{}{}{}", part, (fault->path.empty() || fault->path.starts_with('[')) ? "" : ".", fault->path);
	}

	return fault;
}

//////////////////////////////////////////////////////////////////////////
std::optional<SFault> MakeFault(std::string message)
{
	return message.empty() ? std::nullopt : std::optional<SFault>{ SFault{ .message = std::move(message) } };
}

//////////////////////////////////////////////////////////////////////////
std::optional<SFault> FindRangeFaultOfType(SFieldMeta const& meta, STypeInfo const& type, void const* const pValue)
{
	std::optional<SFault> fault{};

	switch (type.kind)
	{
		case EKind::UInt8:
		{
			fault = MakeFault(FindNumberFault(meta, static_cast<double>(*static_cast<uint8_t const*>(pValue))));
			break;
		}
		case EKind::Int32:
		{
			fault = MakeFault(FindNumberFault(meta, static_cast<double>(*static_cast<int32_t const*>(pValue))));
			break;
		}
		case EKind::UInt32:
		{
			fault = MakeFault(FindNumberFault(meta, static_cast<double>(*static_cast<uint32_t const*>(pValue))));
			break;
		}
		case EKind::Float:
		{
			fault = MakeFault(FindNumbersFault(meta, std::span{ static_cast<float const*>(pValue), 1u }));
			break;
		}
		case EKind::Vec2:
		{
			fault = MakeFault(FindNumbersFault(meta, std::span{ &static_cast<Math::Vec2 const*>(pValue)->x, 2u }));
			break;
		}
		case EKind::Vec3:
		{
			fault = MakeFault(FindNumbersFault(meta, std::span{ &static_cast<Math::Vec3 const*>(pValue)->x, 3u }));
			break;
		}
		case EKind::Vec4:
		{
			fault = MakeFault(FindNumbersFault(meta, std::span{ &static_cast<Math::Vec4 const*>(pValue)->x, 4u }));
			break;
		}
		case EKind::Quat:
		{
			Math::Quat const& quat{ *static_cast<Math::Quat const*>(pValue) };
			float const       numbers[4]{ quat.x, quat.y, quat.z, quat.w };

			fault = MakeFault(FindNumbersFault(meta, numbers));
			break;
		}
		case EKind::Row:
		{
			for (SFieldInfo const& field : type.fields)
			{
				fault = fault.has_value() ? std::move(fault) : At(field.name, FindRangeFaultOfType(meta, *field.pType, GetFieldValue(field, pValue)));
			}
			break;
		}
		case EKind::List:
		{
			for (size_t index{ 0u }; (index < type.pList->getSize(pValue)) && !fault.has_value(); ++index)
			{
				fault = At(std::format("[{}]", index), FindRangeFaultOfType(meta, type.pList->getElementType(), type.pList->getElement(pValue, index)));
			}
			break;
		}
		case EKind::Optional:
		{
			void const* const pHeld{ type.pOptional->getHeld(pValue) };

			fault = (pHeld != nullptr) ? FindRangeFaultOfType(meta, *type.pOptional->pHeld, pHeld) : std::nullopt;
			break;
		}
		case EKind::Text:
		{
			std::string const& text{ *static_cast<std::string const*>(pValue) };

			fault = MakeFault((meta.isFileName && !text.empty() && !IsFileName(text)) ? "is no file's name" : "");
			break;
		}
		case EKind::Bool:
		case EKind::Coded:
		case EKind::Raw:
		case EKind::Enum:
		case EKind::Object:
		case EKind::StandIn:
		{
			break;
		}
	}

	return fault;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
std::optional<SFault> FindRangeFault(SFieldInfo const& field, void const* const pValue)
{
	return FindRangeFaultOfType(field.meta, *field.pType, pValue);
}

//////////////////////////////////////////////////////////////////////////
std::optional<SFault> FindFault(STypeInfo const& type, void const* const pValue)
{
	std::optional<SFault> fault{};

	if (type.kind == EKind::Optional)
	{
		void const* const pHeld{ type.pOptional->getHeld(pValue) };

		fault = (pHeld != nullptr) ? FindFault(*type.pOptional->pHeld, pHeld) : std::nullopt;
	}
	else if (type.kind == EKind::List)
	{
		for (size_t index{ 0u }; (index < type.pList->getSize(pValue)) && !fault.has_value(); ++index)
		{
			fault = At(std::format("[{}]", index), FindFault(type.pList->getElementType(), type.pList->getElement(pValue, index)));
		}
	}
	else
	{
		for (SFieldInfo const& field : type.fields)
		{
			if (!fault.has_value())
			{
				void const* const pField{ GetFieldValue(field, pValue) };

				fault = FindRangeFault(field, pField);
				fault = At(field.name, fault.has_value() ? std::move(fault) : FindFault(*field.pType, pField));
			}
		}

		fault = (!fault.has_value() && (type.getFault != nullptr)) ? MakeFault(std::string{ type.getFault(pValue) }) : std::move(fault);
	}

	return fault;
}
} // namespace Tge::Reflection
