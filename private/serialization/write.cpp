#include <tge/serialization/write.hpp>
#include "writer.hpp"

namespace Tge::Serialization
{
//////////////////////////////////////////////////////////////////////////
Json::SNode& WriteValue(Json::CDocument& document, Reflection::STypeInfo const& type, void const* const pValue, EScope const scope,
                        std::vector<SIssue>& issues)
{
	Impl::CWriter      writer{ document, scope, issues };
	Json::SNode* const pNode{ writer.WriteValue(type, pValue, Reflection::GetDefault(type), Impl::SPath{}) };

	return (pNode != nullptr) ? *pNode : document.MakeNode(Json::EKind::Null);
}
} // namespace Tge::Serialization
