#ifndef _LCY_ASIO_SIGNAL_SET_HPP_
#define _LCY_ASIO_SIGNAL_SET_HPP_

#include "lcy/asio/io_context.hpp"
#include "lcy/asio/detail/basic_signal_set.hpp"

namespace lcy
{
namespace asio
{

typedef detail::basic_signal_set<
    io_context
> signal_set;

}	// namespace asio
}	// namespace lcy

#endif	// _LCY_ASIO_SIGNAL_SET_HPP_
