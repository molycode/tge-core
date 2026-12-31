#include <tge/serialization/read.hpp>
#include "reader.hpp"

#include <tge/reflection/assign.hpp>

#include <string>
#include <utility>

namespace Tge::Serialization
{
//////////////////////////////////////////////////////////////////////////
bool ReadValue(Json::SNode const& node, Reflection::STypeInfo const& type, void* const pValue, std::vector<SIssue>& issues)
{
	Impl::CReader reader{ issues };
	std::string   fault{ reader.ReadValue(node, type, pValue, Reflection::GetDefault(type), Impl::SPath{}) };
	bool const    isRead{ fault.empty() };

	if (!isRead)
	{
		Reflection::Assign(type, pValue, Reflection::GetDefault(type));
		issues.emplace_back(node.line, "", std::move(fault));
	}

	return isRead;
}
} // namespace Tge::Serialization
