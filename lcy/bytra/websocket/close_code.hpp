#ifndef _LCY_BYTRA_WEBSOCKET_CLOSE_CODE_HPP_
#define _LCY_BYTRA_WEBSOCKET_CLOSE_CODE_HPP_

namespace lcy
{
namespace bytra
{
namespace websocket
{

#define LCY_BYTRA_WEBSOCKET_CLOSE_CODE_MAP(XX)                          \
    XX(1000, normal_closure,             Normal Closure)                \
    XX(1001, going_away,                 Going Away)                    \
    XX(1002, protocol_error,             Protocol Error)                \
    XX(1003, unsupported_data,           Unsupported Data)              \
    XX(1007, invalid_frame_payload_data, Invalid frame payload data)    \
    XX(1008, policy_violation,           Policy Violation)              \
    XX(1009, message_too_big,            Message Too Big)               \
    XX(1010, mandatory_extension,        Mandatory Ext.)                \
    XX(1011, internal_error,             Internal Error)                \
    XX(1012, service_restart,            Service Restart)               \
    XX(1013, try_again_later,            Try Again Later)               \
    XX(1014, bad_gateway,                Bad Gateway)                   \


enum close_code
{
#define XX(xx_code, xx_name, xx_string) \
        xx_name = xx_code,
    LCY_BYTRA_WEBSOCKET_CLOSE_CODE_MAP(XX)
#undef XX
};

inline bool is_valid_close_code(int code)
{
    if ( code >= 3000 && code <= 4999 ) {
        return true;
    }

    switch ( code ) {
    case 1000:
    case 1001:
    case 1002:
    case 1003:
    case 1007:
    case 1008:
    case 1009:
    case 1010:
    case 1011:
    case 1012:
    case 1013:
    case 1014:
        return true;
    default:
        return false;
    }
}

inline const char* close_code_to_string(close_code code)
{
    switch ( code ) {
    #define XX(xx_code, xx_name, xx_string) \
            case xx_code : { return #xx_string; }
        LCY_BYTRA_WEBSOCKET_CLOSE_CODE_MAP(XX)
    #undef XX
        default : { return "Unknown"; }
    }
}

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_CLOSE_CODE_HPP_
