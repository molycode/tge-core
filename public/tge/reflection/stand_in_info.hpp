#pragma once

namespace Tge::Reflection
{
struct STypeInfo;

struct SStandInInfo final
{
	STypeInfo const* pType{ nullptr };
	void           (*toStandIn)(void const* pValue, void* pStandIn){ nullptr };
	bool           (*fromStandIn)(void const* pStandIn, void* pValue){ nullptr };  // false leaves the value as it was
	bool           (*areEqual)(void const* pLeft, void const* pRight){ nullptr };  // of two values, as `assign`
	void           (*assign)(void* pTo, void const* pFrom){ nullptr };
};
} // namespace Tge::Reflection
