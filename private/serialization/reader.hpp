#pragma once

#include "path.hpp"

#include <tge/json/node.hpp>
#include <tge/reflection/type_info.hpp>
#include <tge/serialization/issue.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace Tge::Serialization::Impl
{
// Reads one tree of nodes into one value. A fault is a sentence's end that says why a node is none of its type, empty for nothing: whoever asked for the
// value says what is done without it.
class CReader final
{
public:

	explicit CReader(std::vector<SIssue>& issues)
		: m_issues{ issues }
	{
	}

	~CReader() = default;

	// `pValue` equals `pDefault`, and is left anyhow where there is a fault.
	std::string ReadValue(Json::SNode const& node, Reflection::STypeInfo const& type, void* pValue, void const* pDefault, SPath const& path);

	void AddIssue(Json::SNode const& node, SPath const& path, std::string message, EIssueKind kind = EIssueKind::Loss);

private:

	// Where the file states a field, if it does.
	struct SStatedField final
	{
		Json::SNode const* pNode{ nullptr };
		bool               isFormer{ false };  // by the name it had
	};

	// An object while it is read.
	struct SOpenObject final
	{
		Json::SNode const&           node;
		Reflection::STypeInfo const& type;
		void*                        pValue{ nullptr };
		void const*                  pDefault{ nullptr };
		SPath const&                 path;
		size_t                       firstField{ 0u };  // of m_statedFields, which has one for each of its type's
	};

	std::string ReadOptional(Json::SNode const& node, Reflection::STypeInfo const& type, void* pValue, SPath const& path);
	std::string ReadList(Json::SNode const& node, Reflection::STypeInfo const& type, void* pValue, SPath const& path);
	std::string ReadRow(Json::SNode const& node, Reflection::STypeInfo const& type, void* pValue, void const* pDefault, SPath const& path);
	std::string ReadStandIn(Json::SNode const& node, Reflection::STypeInfo const& type, void* pValue, SPath const& path);
	std::string ReadObject(Json::SNode const& node, Reflection::STypeInfo const& type, void* pValue, void const* pDefault, SPath const& path);

	// Finds each field's node before any is read, so that of a key stated twice only the last is. `prefix` is what the names of the fields in a block begin
	// with, its dot included.
	void FindFields(Json::SNode const& block, std::string_view prefix, SOpenObject const& object);
	void TakeField(Json::SNode const& node, std::string_view name, Reflection::SFieldInfo const& field, SOpenObject const& object);

	// The fault is the object's, and only of a field that its type requires.
	std::string ReadField(SOpenObject const& object, size_t index);

	// The type's own rule is asked once all is read, as it may be broken only until the next field. The field whose default mends it is not taken; where
	// none does, the object is none.
	std::string Mend(SOpenObject const& object);

	std::vector<SIssue>&      m_issues;
	std::vector<SStatedField> m_statedFields{};  // of the objects being read, the innermost one's last
};
} // namespace Tge::Serialization::Impl
