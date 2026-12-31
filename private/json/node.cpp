#include <tge/json/node.hpp>

#include <tge/assert.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <system_error>

namespace Tge::Json
{
namespace
{
//////////////////////////////////////////////////////////////////////////
template <typename T>
std::from_chars_result Parse(std::string_view const digits, T& outNumber)
{
	return std::from_chars(digits.data(), digits.data() + digits.size(), outNumber);
}

//////////////////////////////////////////////////////////////////////////
// One nearer to nothing than the type goes is nothing, and from_chars tells it from one too large by neither its error nor its value:
// the place of its first digit that is no zero does, counted from the point.
bool IsTooSmall(std::string_view digits)
{
	size_t const           exponentAt{ digits.find_first_of("eE") };
	std::string_view const exponentDigits{ (exponentAt != std::string_view::npos) ? digits.substr(exponentAt + 1u) : std::string_view{} };
	bool const             isBelow{ exponentDigits.starts_with('-') };
	int64_t                exponent{ 0 };

	if (!exponentDigits.empty() && (Parse(exponentDigits.substr(exponentDigits.starts_with('+') ? 1u : 0u), exponent).ec != std::errc{}))
	{
		exponent = isBelow ? std::numeric_limits<int32_t>::min() : std::numeric_limits<int32_t>::max();
	}

	// Past these no digits there are make a difference, and the sum below stays in what it is counted in.
	exponent = std::clamp<int64_t>(exponent, std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max());
	digits   = digits.substr(0u, exponentAt);
	digits.remove_prefix(digits.starts_with('-') ? 1u : 0u);

	size_t const  pointAt{ std::min(digits.find('.'), digits.size()) };
	size_t const  firstAt{ std::min(digits.find_first_not_of("0."), digits.size()) };
	int64_t const place{ static_cast<int64_t>(pointAt) - static_cast<int64_t>(firstAt) };

	return (place + exponent) < 0;
}

//////////////////////////////////////////////////////////////////////////
template <typename T>
bool ToReal(SNode const& node, T& outNumber)
{
	T    number{};
	bool isNumber{ node.kind == EKind::Number };

	if (isNumber)
	{
		std::from_chars_result const parsed{ Parse(node.text, number) };

		if (parsed.ec == std::errc::result_out_of_range)
		{
			number   = T{};
			isNumber = IsTooSmall(node.text);
		}
		else
		{
			isNumber = (parsed.ec == std::errc{}) && std::isfinite(number);
		}
	}

	if (isNumber)
	{
		outNumber = number;
	}

	return isNumber;
}

//////////////////////////////////////////////////////////////////////////
template <typename T>
bool ToWhole(SNode const& node, T& outNumber)
{
	T    number{};
	bool isNumber{ node.kind == EKind::Number };

	if (isNumber)
	{
		std::from_chars_result const parsed{ Parse(node.text, number) };

		isNumber = (parsed.ec == std::errc{}) && (parsed.ptr == (node.text.data() + node.text.size()));
	}

	if (isNumber)
	{
		outNumber = number;
	}

	return isNumber;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
SNode const* FindChild(SNode const& object, std::string_view const key)
{
	SNode const* pFound{ nullptr };

	if (object.kind == EKind::Object)
	{
		for (SNode const* pChild{ object.pFirst }; pChild != nullptr; pChild = pChild->pNext)
		{
			pFound = (pChild->key == key) ? pChild : pFound;
		}
	}

	return pFound;
}

//////////////////////////////////////////////////////////////////////////
SNode* FindChild(SNode& object, std::string_view const key)
{
	return const_cast<SNode*>(FindChild(static_cast<SNode const&>(object), key));
}

//////////////////////////////////////////////////////////////////////////
void AppendChild(SNode& parent, SNode& child)
{
	TGE_ASSERT((parent.kind == EKind::List) || (parent.kind == EKind::Object), "Only a list and an object have children");
	TGE_ASSERT(child.pNext == nullptr, "A node is appended while it is another's child");

	(parent.pLast != nullptr ? parent.pLast->pNext : parent.pFirst) = &child;
	parent.pLast = &child;
	++parent.numChildren;
}

//////////////////////////////////////////////////////////////////////////
void RemoveChild(SNode& parent, SNode& child)
{
	SNode* pBefore{ nullptr };
	SNode* pAt{ parent.pFirst };

	while ((pAt != nullptr) && (pAt != &child))
	{
		pBefore = pAt;
		pAt     = pAt->pNext;
	}

	TGE_ASSERT(pAt != nullptr, "A node is removed from one it is no child of");

	if (pAt != nullptr)
	{
		(pBefore != nullptr ? pBefore->pNext : parent.pFirst) = child.pNext;
		parent.pLast = (parent.pLast == &child) ? pBefore : parent.pLast;
		child.pNext  = nullptr;
		--parent.numChildren;
	}
}

//////////////////////////////////////////////////////////////////////////
bool ToNumber(SNode const& node, float& outNumber)
{
	return ToReal(node, outNumber);
}

//////////////////////////////////////////////////////////////////////////
bool ToNumber(SNode const& node, double& outNumber)
{
	return ToReal(node, outNumber);
}

//////////////////////////////////////////////////////////////////////////
bool ToNumber(SNode const& node, int64_t& outNumber)
{
	return ToWhole(node, outNumber);
}

//////////////////////////////////////////////////////////////////////////
bool ToNumber(SNode const& node, uint64_t& outNumber)
{
	return ToWhole(node, outNumber);
}
} // namespace Tge::Json
