#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_SHA1_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_SHA1_HPP_

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

inline std::uint32_t rotl32(std::uint32_t value, int bits)
{
    return ( value << bits ) | ( value >> ( 32 - bits ) );
}

inline void sha1_transform(std::uint32_t state[5],
    const unsigned char block[64])
{
    std::uint32_t w[80];

    for ( int i = 0; i < 16; ++i ) {
        w[i] = ( static_cast<std::uint32_t>(block[i * 4]) << 24 )
            | ( static_cast<std::uint32_t>(block[i * 4 + 1]) << 16 )
            | ( static_cast<std::uint32_t>(block[i * 4 + 2]) << 8 )
            | static_cast<std::uint32_t>(block[i * 4 + 3]);
    }

    for ( int i = 16; i < 80; ++i ) {
        w[i] = rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }

    std::uint32_t a = state[0];
    std::uint32_t b = state[1];
    std::uint32_t c = state[2];
    std::uint32_t d = state[3];
    std::uint32_t e = state[4];

    for ( int i = 0; i < 80; ++i ) {
        std::uint32_t f = 0;
        std::uint32_t k = 0;

        if ( i < 20 ) {
            f = ( b & c ) | ( ( ~b ) & d );
            k = 0x5A827999u;
        } else if ( i < 40 ) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1u;
        } else if ( i < 60 ) {
            f = ( b & c ) | ( b & d ) | ( c & d );
            k = 0x8F1BBCDCu;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6u;
        }

        std::uint32_t temp = rotl32(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = rotl32(b, 30);
        b = a;
        a = temp;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

inline void sha1(const void* data, std::size_t size,
    unsigned char digest[20])
{
    std::uint32_t state[5] = {
        0x67452301u,
        0xEFCDAB89u,
        0x98BADCFEu,
        0x10325476u,
        0xC3D2E1F0u
    };

    const unsigned char* p = static_cast<const unsigned char*>(data);
    std::size_t processed = 0;

    while ( size - processed >= 64 ) {
        sha1_transform(state, p + processed);
        processed += 64;
    }

    unsigned char block[64];
    std::memset(block, 0, sizeof(block));

    std::size_t remaining = size - processed;
    if ( remaining > 0 ) {
        std::memcpy(block, p + processed, remaining);
    }
    block[remaining] = 0x80;

    if ( remaining >= 56 ) {
        sha1_transform(state, block);
        std::memset(block, 0, sizeof(block));
    }

    std::uint64_t bits = static_cast<std::uint64_t>(size) * 8;
    for ( int i = 0; i < 8; ++i ) {
        block[56 + i] = static_cast<unsigned char>(
            ( bits >> ( 56 - i * 8 ) ) & 0xFF );
    }

    sha1_transform(state, block);

    for ( int i = 0; i < 5; ++i ) {
        digest[i * 4] = static_cast<unsigned char>(
            ( state[i] >> 24 ) & 0xFF );
        digest[i * 4 + 1] = static_cast<unsigned char>(
            ( state[i] >> 16 ) & 0xFF );
        digest[i * 4 + 2] = static_cast<unsigned char>(
            ( state[i] >> 8 ) & 0xFF );
        digest[i * 4 + 3] = static_cast<unsigned char>(
            state[i] & 0xFF );
    }
}

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_SHA1_HPP_
