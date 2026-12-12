#ifndef _LCY_BYTRA_WEBSOCKET_OPCODE_HPP_
#define _LCY_BYTRA_WEBSOCKET_OPCODE_HPP_

namespace lcy
{
namespace bytra
{
namespace websocket
{

enum class opcode : unsigned char
{
    continuation = 0x0,
    text         = 0x1,
    binary       = 0x2,
    close        = 0x8,
    ping         = 0x9,
    pong         = 0xA
};

inline bool is_control_opcode(opcode op)
{
    return ( static_cast<unsigned char>(op) & 0x08 ) != 0;
}

inline bool is_data_opcode(opcode op)
{
    return op == opcode::text || op == opcode::binary;
}

inline bool is_known_opcode(opcode op)
{
    switch ( op ) {
    case opcode::continuation:
    case opcode::text:
    case opcode::binary:
    case opcode::close:
    case opcode::ping:
    case opcode::pong:
        return true;
    default:
        return false;
    }
}

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_OPCODE_HPP_
