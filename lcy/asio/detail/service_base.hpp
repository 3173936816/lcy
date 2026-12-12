#ifndef _LCY_ASIO_DETAIL_SERVICE_BASE_HPP_
#define _LCY_ASIO_DETAIL_SERVICE_BASE_HPP_

#include "lcy/noncopyable.hpp"

namespace lcy
{
namespace asio
{
namespace detail
{

class service_base :
	private noncopyable
{
public:
	class service_id
	{
	public:
		explicit service_id(void* id) : id_(id) {}
		
		operator void*() const
		{
			return id_;
		}

	private:
		void* id_;
	};

public:
	virtual ~service_base() {}
	
	virtual void cleanup() = 0;
	virtual service_id get_id() const = 0;
};

}	// namespace detail
}	// namespace asio
}	// namespace lcy

#endif	// _LCY_ASIO_DETAIL_SERVICE_BASE_HPP_
