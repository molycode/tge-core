#pragma once

#include "path.hpp"

#include <tge/json/document.hpp>
#include <tge/reflection/type_info.hpp>
#include <tge/serialization/issue.hpp>
#include <tge/serialization/scope.hpp>

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace Tge::Serialization::Impl
{
// Makes one value's nodes in one document.
class CWriter final
{
public:

	CWriter(Json::CDocument& document, EScope const scope, std::vector<SIssue>& issues)
		: m_document{ document }
		, m_issues{ issues }
		, m_scope{ scope }
	{
	}

	~CWriter() = default;

	// None where no file can hold the value, which is an issue then.
	Json::SNode* WriteValue(Reflection::STypeInfo const& type, void const* pValue, void const* pDefault, SPath const& path);

private:

	Json::SNode* WriteKind(Reflection::STypeInfo const& type, void const* pValue, void const* pDefault, SPath const& path);
	Json::SNode* WriteField(Reflection::SFieldInfo const& field, void const* pValue, void const* pDefault, SPath const& path);
	Json::SNode* WriteObject(Reflection::STypeInfo const& type, void const* pValue, void const* pDefault, SPath const& path);
	Json::SNode* WriteFloat(float value, SPath const& path);
	Json::SNode* WriteFloats(std::span<float const> values, SPath const& path);
	Json::SNode* WriteRaw(std::string const& text, SPath const& path);
	Json::SNode* WriteText(std::string const& text, SPath const& path);
	Json::SNode* WriteEnum(Reflection::STypeInfo const& type, void const* pValue, SPath const& path);
	Json::SNode* WriteList(Reflection::STypeInfo const& type, void const* pValue, SPath const& path);
	Json::SNode* WriteRow(Reflection::STypeInfo const& type, void const* pValue, void const* pDefault, SPath const& path);
	Json::SNode* WriteStandIn(Reflection::STypeInfo const& type, void const* pValue, SPath const& path);

	void AddIssue(SPath const& path, std::string message);

	Json::CDocument&     m_document;
	std::vector<SIssue>& m_issues;
	EScope               m_scope{ EScope::Changes };
	size_t               m_depth{ 0u };  // of the lists and objects the value being written is in
};
} // namespace Tge::Serialization::Impl
