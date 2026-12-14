#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_MASK_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_MASK_HPP_

#include <cstddef>
#include <cstdint>
#include <string>

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

inline void mask_key_from_uint32(std::uint32_t mask, unsigned char key[4])
{
    key[0] = static_cast<unsigned char>(( mask >> 24 ) & 0xFF);
    key[1] = static_cast<unsigned char>(( mask >> 16 ) & 0xFF);
    key[2] = static_cast<unsigned char>(( mask >> 8 ) & 0xFF);
    key[3] = static_cast<unsigned char>(mask & 0xFF);
}

inline void append_masked(std::string& out,
    const char* data, std::size_t size,
    const unsigned char key[4])
{
    for ( std::size_t i = 0; i < size; ++i ) {
        out.push_back(static_cast<char>(
            static_cast<unsigned char>(data[i]) ^ key[i & 3]));
    }
}

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_MASK_HPP_
