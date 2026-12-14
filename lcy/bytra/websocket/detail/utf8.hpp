#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_UTF8_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_UTF8_HPP_

#include <cstddef>

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

inline bool utf8_valid(const char* data, std::size_t size)
{
    const unsigned char* p = reinterpret_cast<const unsigned char*>(data);
    std::size_t i = 0;

    while ( i < size ) {
        unsigned char c = p[i];

        if ( c < 0x80 ) {
            ++i;
            continue;
        }

        std::size_t need = 0;
        unsigned int code = 0;

        if ( ( c & 0xE0 ) == 0xC0 ) {
            need = 1;
            code = c & 0x1F;
        } else if ( ( c & 0xF0 ) == 0xE0 ) {
            need = 2;
            code = c & 0x0F;
        } else if ( ( c & 0xF8 ) == 0xF0 ) {
            need = 3;
            code = c & 0x07;
        } else {
            return false;
        }

        if ( i + need >= size ) {
            return false;
        }

        for ( std::size_t k = 1; k <= need; ++k ) {
            unsigned char cc = p[i + k];
            if ( ( cc & 0xC0 ) != 0x80 ) {
                return false;
            }
            code = ( code << 6 ) | ( cc & 0x3F );
        }

        if ( need == 1 && code < 0x80 ) {
            return false;
        }
        if ( need == 2 && code < 0x800 ) {
            return false;
        }
        if ( need == 3 && code < 0x10000 ) {
            return false;
        }
        if ( code >= 0xD800 && code <= 0xDFFF ) {
            return false;
        }
        if ( code > 0x10FFFF ) {
            return false;
        }

        i += need + 1;
    }

    return true;
}

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_UTF8_HPP_
