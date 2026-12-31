#pragma once

#include <tge/reflection/type_info.hpp>
#include <memory>

namespace Tge::Reflection
{
// A value of a described type, for whoever does not know the type: what an edit was and is, what is put aside while another is tried.
class CValue final
{
public:

	explicit CValue(STypeInfo const& type);  // its default
	CValue(STypeInfo const& type, void const* pValue);
	CValue(CValue const& other);
	CValue(CValue&&) noexcept = default;
	CValue& operator=(CValue const& other);
	CValue& operator=(CValue&&) noexcept = default;
	~CValue() = default;

	void Set(void const* pValue);
	void CopyTo(void* pValue) const;

	void*            Get() const { return m_pValue.get(); }
	STypeInfo const& GetType() const { return *m_pType; }

private:

	STypeInfo const*                       m_pType;
	std::unique_ptr<void, void (*)(void*)> m_pValue;
};
} // namespace Tge::Reflection
