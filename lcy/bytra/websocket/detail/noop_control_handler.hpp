#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_NOOP_CONTROL_HANDLER_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_NOOP_CONTROL_HANDLER_HPP_

#include "lcy/bytra/websocket/control_frame.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

struct noop_control_handler
{
    void operator()(const control_frame&) const {}
};

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_NOOP_CONTROL_HANDLER_HPP_
