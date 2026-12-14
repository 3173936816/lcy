#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_BASE64_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_BASE64_HPP_

#include <cstddef>
#include <string>

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

inline const char* base64_alphabet()
{
    return "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
}

inline std::string base64_encode(const unsigned char* data, std::size_t size)
{
    const char* alphabet = base64_alphabet();
    std::string out;
    out.reserve(( ( size + 2 ) / 3 ) * 4);

    std::size_t i = 0;
    while ( i + 3 <= size ) {
        unsigned int value = ( static_cast<unsigned int>(data[i]) << 16 )
            | ( static_cast<unsigned int>(data[i + 1]) << 8 )
            | static_cast<unsigned int>(data[i + 2]);

        out.push_back(alphabet[( value >> 18 ) & 0x3F]);
        out.push_back(alphabet[( value >> 12 ) & 0x3F]);
        out.push_back(alphabet[( value >> 6 ) & 0x3F]);
        out.push_back(alphabet[value & 0x3F]);

        i += 3;
    }

    std::size_t remaining = size - i;

    if ( remaining == 1 ) {
        unsigned int value = static_cast<unsigned int>(data[i]) << 16;
        out.push_back(alphabet[( value >> 18 ) & 0x3F]);
        out.push_back(alphabet[( value >> 12 ) & 0x3F]);
        out.push_back('=');
        out.push_back('=');
    } else if ( remaining == 2 ) {
        unsigned int value = ( static_cast<unsigned int>(data[i]) << 16 )
            | ( static_cast<unsigned int>(data[i + 1]) << 8 );
        out.push_back(alphabet[( value >> 18 ) & 0x3F]);
        out.push_back(alphabet[( value >> 12 ) & 0x3F]);
        out.push_back(alphabet[( value >> 6 ) & 0x3F]);
        out.push_back('=');
    }

    return out;
}

inline int base64_value(unsigned char c)
{
    if ( c >= 'A' && c <= 'Z' ) {
        return static_cast<int>(c - 'A');
    }
    if ( c >= 'a' && c <= 'z' ) {
        return static_cast<int>(c - 'a') + 26;
    }
    if ( c >= '0' && c <= '9' ) {
        return static_cast<int>(c - '0') + 52;
    }
    if ( c == '+' ) {
        return 62;
    }
    if ( c == '/' ) {
        return 63;
    }

    return -1;
}

inline bool base64_decode(const std::string& input, std::string& output)
{
    output.clear();

    if ( input.empty() || ( input.size() % 4 ) != 0 ) {
        return false;
    }

    std::size_t padding = 0;
    if ( input[input.size() - 1] == '=' ) {
        padding = 1;
        if ( input.size() >= 2 && input[input.size() - 2] == '=' ) {
            padding = 2;
        }
    }

    for ( std::size_t i = 0; i < input.size() - padding; ++i ) {
        if ( input[i] == '=' ) {
            return false;
        }
    }

    for ( std::size_t i = 0; i < input.size(); i += 4 ) {
        int v0 = base64_value(static_cast<unsigned char>(input[i]));
        int v1 = base64_value(static_cast<unsigned char>(input[i + 1]));

        if ( v0 < 0 || v1 < 0 ) {
            return false;
        }

        int v2 = 0;
        int v3 = 0;

        if ( input[i + 2] == '=' ) {
            if ( input[i + 3] != '=' ) {
                return false;
            }
        } else {
            v2 = base64_value(static_cast<unsigned char>(input[i + 2]));
            if ( v2 < 0 ) {
                return false;
            }

            if ( input[i + 3] == '=' ) {
                v3 = 0;
            } else {
                v3 = base64_value(static_cast<unsigned char>(input[i + 3]));
                if ( v3 < 0 ) {
                    return false;
                }
            }
        }

        unsigned int value = ( static_cast<unsigned int>(v0) << 18 )
            | ( static_cast<unsigned int>(v1) << 12 )
            | ( static_cast<unsigned int>(v2) << 6 )
            | static_cast<unsigned int>(v3);

        output.push_back(static_cast<char>(( value >> 16 ) & 0xFF));

        if ( input[i + 2] != '=' ) {
            output.push_back(static_cast<char>(( value >> 8 ) & 0xFF));
        }
        if ( input[i + 3] != '=' ) {
            output.push_back(static_cast<char>(value & 0xFF));
        }
    }

    return true;
}

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_BASE64_HPP_
