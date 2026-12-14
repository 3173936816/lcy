#ifndef _LCY_BYTRA_WEBSOCKET_MESSAGE_PARSER_HPP_
#define _LCY_BYTRA_WEBSOCKET_MESSAGE_PARSER_HPP_

#include <cstddef>
#include <string>

#include "lcy/noncopyable.hpp"
#include "lcy/system/error.hpp"
#include "lcy/bytra/websocket/role.hpp"
#include "lcy/bytra/websocket/opcode.hpp"
#include "lcy/bytra/websocket/control_frame.hpp"
#include "lcy/bytra/websocket/message.hpp"
#include "lcy/bytra/websocket/detail/error.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{

template <typename DynamicBuffer>
class message_parser :
    private noncopyable
{
public:
    typedef DynamicBuffer dynamic_buffer_type;
    typedef message<dynamic_buffer_type> message_type;

public:
    inline explicit message_parser(role r);

    inline void set_max_frame_size(std::size_t limit);
    inline std::size_t get_max_frame_size() const;

    inline void set_max_message_size(std::size_t limit);
    inline std::size_t get_max_message_size() const;

    inline role get_role() const;
    inline std::size_t get_parsed_bytes() const;
    inline const control_frame& get_control_frame() const;

    inline void reset();

    inline std::size_t parse_header(const char* data,
        std::size_t size, message_type& message,
        lcy::system::error_code& ec);
    inline std::size_t parse_body(const char* data,
        std::size_t size, message_type& message,
        lcy::system::error_code& ec);
    inline std::size_t parse(const char* data,
        std::size_t size, message_type& message,
        lcy::system::error_code& ec);

private:
    enum class state
    {
        message_start,
        frame_header,
        frame_payload
    };

    enum class header_phase
    {
        base,
        extended,
        mask,
        done
    };

    inline std::size_t run(const char* data,
        std::size_t size, message_type& message,
        lcy::system::error_code& ec);
    inline std::size_t parse_frame_header(const char* data,
        std::size_t size, message_type& message,
        lcy::system::error_code& ec);
    inline std::size_t parse_frame_payload(const char* data,
        std::size_t size, message_type& message,
        lcy::system::error_code& ec);
    inline void finish_frame(message_type& message,
        lcy::system::error_code& ec);
    inline bool decode_header(message_type& message,
        lcy::system::error_code& ec);
    inline void reset_frame_header();

private:
    role role_;
    std::size_t max_frame_size_;
    std::size_t max_message_size_;

    state state_;
    header_phase header_phase_;
    unsigned char header_[14];
    std::size_t header_have_;
    std::size_t header_need_;

    bool fin_;
    bool masked_;
    opcode frame_opcode_;
    unsigned char mask_key_[4];
    std::size_t frame_payload_len_;
    std::size_t frame_payload_remaining_;
    std::size_t frame_payload_offset_;

    std::size_t message_size_;
    bool fragmented_;
    opcode message_opcode_;

    std::string control_payload_;
    control_frame control_frame_;
    std::size_t parsed_bytes_;
};

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#include "lcy/bytra/websocket/detail/impl/message_parser.ipp"

#endif  // _LCY_BYTRA_WEBSOCKET_MESSAGE_PARSER_HPP_
