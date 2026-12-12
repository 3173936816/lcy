#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_CLIENT_KEY_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_CLIENT_KEY_HPP_

#include <cstdint>
#include <random>
#include <string>

#include "lcy/bytra/websocket/detail/base64.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

inline bool is_valid_client_key(const std::string& key)
{
    std::string decoded;

    if ( !base64_decode(key, decoded) ) {
        return false;
    }

    return decoded.size() == 16;
}

inline void generate_client_key(std::string& key)
{
    unsigned char bytes[16];
    std::random_device device;

    for ( int i = 0; i < 16; ++i ) {
        bytes[i] = static_cast<unsigned char>(device() & 0xFFu);
    }

    base64_encode(bytes, sizeof(bytes), key);
}

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_CLIENT_KEY_HPP_
