#ifndef _LCY_BYTRA_WEBSOCKET_ERROR_HPP_
#define _LCY_BYTRA_WEBSOCKET_ERROR_HPP_

namespace lcy
{
namespace bytra
{
namespace websocket
{

#define LCY_BYTRA_WEBSOCKET_ERROR_NUMBER_MAP(XX)                 \
    XX(success,              0, Success)                        \
    XX(wait_more,            1, Wait more data)                 \
    XX(control_frame_ready,  2, Control frame ready)            \
    XX(invalid_state,        3, Invalid state)                  \
    XX(frame_too_large,      4, Frame too large)                \
    XX(message_too_large,    5, Message too large)              \
    XX(invalid_frame,        6, Invalid frame)                  \
    XX(invalid_mask,         7, Invalid mask)                   \
    XX(invalid_utf8,         8, Invalid UTF-8)                  \
    XX(invalid_close_code,   9, Invalid close code)             \
    XX(closed,              10, Connection closed)              \
    XX(invalid_handshake,   11, Invalid handshake)              \


enum error
{
#define XX(xx_errnum, xx_custom_num, xx_errmsg) \
        xx_errnum = xx_custom_num,
    LCY_BYTRA_WEBSOCKET_ERROR_NUMBER_MAP(XX)
#undef XX
};

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_ERROR_HPP_
