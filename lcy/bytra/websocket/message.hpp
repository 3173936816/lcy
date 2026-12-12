#ifndef _LCY_BYTRA_WEBSOCKET_MESSAGE_HPP_
#define _LCY_BYTRA_WEBSOCKET_MESSAGE_HPP_

#include "lcy/bytra/websocket/opcode.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{

template <typename DynamicBuffer>
class message
{
public:
    typedef DynamicBuffer dynamic_buffer_type;

public:
    message() : opcode_(opcode::text) {}

    explicit message(opcode op) : opcode_(op) {}

    opcode get_opcode() const
    {
        return opcode_;
    }

    void set_opcode(opcode op)
    {
        opcode_ = op;
    }

    dynamic_buffer_type& body_container()
    {
        return body_container_;
    }

    const dynamic_buffer_type& body_container() const
    {
        return body_container_;
    }

private:
    opcode opcode_;
    dynamic_buffer_type body_container_;
};

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_MESSAGE_HPP_
