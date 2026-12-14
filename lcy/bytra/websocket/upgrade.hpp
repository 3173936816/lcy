#ifndef _LCY_BYTRA_WEBSOCKET_UPGRADE_HPP_
#define _LCY_BYTRA_WEBSOCKET_UPGRADE_HPP_

#include <cstddef>
#include <string>
#include <utility>

#include "lcy/system/error.hpp"
#include "lcy/bytra/http/stream_write.hpp"
#include "lcy/bytra/websocket/handshake.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename Container,
    typename Function
>
void async_upgrade_response(StreamSocket& stream_socket,
    const http::request<DynamicBuffer>& request,
    http::response<DynamicBuffer>& response,
    const Container& supported_subprotocols,
    std::string& selected_subprotocol, Function func)
{
    lcy::system::error_code ec;
    make_upgrade_response(request, response, supported_subprotocols,
        selected_subprotocol, ec);

    if ( ec ) {
        func(ec, 0);
        return;
    }

    http::async_write(stream_socket, response, std::move(func));
}

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename Container,
    typename Function
>
void async_upgrade_response(StreamSocket& stream_socket,
    const http::request<DynamicBuffer>& request,
    http::response<DynamicBuffer>& response,
    const Container& supported_subprotocols, Function func)
{
    std::string selected_subprotocol;

    async_upgrade_response(stream_socket, request, response,
        supported_subprotocols, selected_subprotocol, std::move(func));
}

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_UPGRADE_HPP_
