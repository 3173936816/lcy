#ifndef _LCY_ASIO_STEADY_TIMER_HPP_
#define _LCY_ASIO_STEADY_TIMER_HPP_

#include "lcy/asio/io_context.hpp"
#include "lcy/asio/detail/steady_timer_service.hpp"
#include "lcy/asio/detail/basic_waitable_timer.hpp"

namespace lcy
{
namespace asio
{

typedef detail::basic_waitable_timer<
	io_context,
	detail::steady_timer_service
> steady_timer; 

}	// namespace asio
}	// namespace lcy

#endif	// _LCY_ASIO_STEADY_TIMER_HPP_
