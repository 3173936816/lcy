#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_CLOSE_PAYLOAD_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_CLOSE_PAYLOAD_HPP_

#include <cstddef>
#include <string>

#include "lcy/system/error.hpp"
#include "lcy/bytra/websocket/close_code.hpp"
#include "lcy/bytra/websocket/error.hpp"
#include "lcy/bytra/websocket/detail/error.hpp"
#include "lcy/bytra/websocket/detail/utf8.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

inline int close_code_value(const std::string& payload)
{
    if ( payload.size() < 2 ) {
        return -1;
    }

    return ( static_cast<int>(
            static_cast<unsigned char>(payload[0])) << 8 )
        | static_cast<int>(static_cast<unsigned char>(payload[1]));
}

inline bool validate_close_payload(const std::string& payload,
    lcy::system::error_code& ec)
{
    if ( payload.size() == 1 ) {
        ec = make_websocket_error_code(
            lcy::bytra::websocket::error::invalid_frame);
        return false;
    }

    if ( payload.size() >= 2 ) {
        if ( !is_valid_close_code(close_code_value(payload)) ) {
            ec = make_websocket_error_code(
                lcy::bytra::websocket::error::invalid_close_code);
            return false;
        }

        if ( !utf8_valid(payload.data() + 2, payload.size() - 2) ) {
            ec = make_websocket_error_code(
                lcy::bytra::websocket::error::invalid_utf8);
            return false;
        }
    }

    ec = make_websocket_error_code(
        lcy::bytra::websocket::error::success);
    return true;
}

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_CLOSE_PAYLOAD_HPP_
