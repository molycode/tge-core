#include <tge/reflection/value.hpp>

#include <tge/reflection/assign.hpp>

namespace Tge::Reflection
{
//////////////////////////////////////////////////////////////////////////
CValue::CValue(STypeInfo const& type)
	: m_pType{ &type }
	, m_pValue{ type.create(type), type.destroy }
{
}

//////////////////////////////////////////////////////////////////////////
CValue::CValue(STypeInfo const& type, void const* const pValue)
	: CValue{ type }
{
	Set(pValue);
}

//////////////////////////////////////////////////////////////////////////
CValue::CValue(CValue const& other)
	: CValue{ *other.m_pType, other.m_pValue.get() }
{
}

//////////////////////////////////////////////////////////////////////////
CValue& CValue::operator=(CValue const& other)
{
	if (m_pType == other.m_pType)
	{
		Set(other.m_pValue.get());
	}
	else
	{
		*this = CValue{ other };
	}

	return *this;
}

//////////////////////////////////////////////////////////////////////////
void CValue::Set(void const* const pValue)
{
	Assign(*m_pType, m_pValue.get(), pValue);
}

//////////////////////////////////////////////////////////////////////////
void CValue::CopyTo(void* const pValue) const
{
	Assign(*m_pType, pValue, m_pValue.get());
}
} // namespace Tge::Reflection
