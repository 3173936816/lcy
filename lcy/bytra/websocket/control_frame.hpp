#ifndef _LCY_BYTRA_WEBSOCKET_CONTROL_FRAME_HPP_
#define _LCY_BYTRA_WEBSOCKET_CONTROL_FRAME_HPP_

#include <string>
#include <utility>

#include "lcy/bytra/websocket/opcode.hpp"
#include "lcy/bytra/websocket/close_code.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{

class control_frame
{
public:
    control_frame() : opcode_(opcode::ping) {}

    opcode get_opcode() const
    {
        return opcode_;
    }

    void set_opcode(opcode op)
    {
        opcode_ = op;
    }

    const std::string& get_payload() const
    {
        return payload_;
    }

    void set_payload(std::string payload)
    {
        payload_ = std::move(payload);
    }

    bool has_close_code() const
    {
        return payload_.size() >= 2;
    }

    close_code get_close_code() const
    {
        if ( payload_.size() < 2 ) {
            return static_cast<close_code>(0);
        }

        int code = ( static_cast<int>(
                static_cast<unsigned char>(payload_[0])) << 8 )
            | static_cast<int>(static_cast<unsigned char>(payload_[1]));

        return static_cast<close_code>(code);
    }

    std::string get_close_reason() const
    {
        if ( payload_.size() <= 2 ) {
            return std::string();
        }

        return payload_.substr(2);
    }

private:
    opcode opcode_;
    std::string payload_;
};

inline control_frame make_ping(std::string payload)
{
    control_frame frame;
    frame.set_opcode(opcode::ping);
    frame.set_payload(std::move(payload));

    return frame;
}

inline control_frame make_pong(const control_frame& ping)
{
    control_frame frame;
    frame.set_opcode(opcode::pong);
    frame.set_payload(ping.get_payload());

    return frame;
}

inline control_frame make_close(close_code code, std::string reason)
{
    std::string payload;
    payload.reserve(2 + reason.size());
    payload.push_back(static_cast<char>(
        ( static_cast<int>(code) >> 8 ) & 0xFF ));
    payload.push_back(static_cast<char>(
        static_cast<int>(code) & 0xFF ));
    payload += reason;

    control_frame frame;
    frame.set_opcode(opcode::close);
    frame.set_payload(std::move(payload));

    return frame;
}

inline control_frame make_close()
{
    control_frame frame;
    frame.set_opcode(opcode::close);

    return frame;
}

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_CONTROL_FRAME_HPP_
