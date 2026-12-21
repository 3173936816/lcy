#ifndef _LCY_ASIO_DETAIL_SERVICE_REGISTRY_BASE_HPP_
#define _LCY_ASIO_DETAIL_SERVICE_REGISTRY_BASE_HPP_

#include "lcy/asio/detail/service_base.hpp"

namespace lcy
{
namespace asio
{
namespace detail
{

template <typename Service>
class service_registry_base :
	public service_base
{
public:
	typedef Service service_type;

public:
	static service_id id()
	{
		static int id_ = 0;
		return service_id(&id_);
	}

	service_id get_id() const override
	{
		return this->id();
	}
};

}	// namespace detail
}	// namespace asio
}	// namespace lcy

#endif	// _LCY_ASIO_DETAIL_SERVICE_REGISTRY_BASE_HPP_
