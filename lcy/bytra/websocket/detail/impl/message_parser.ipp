#include <cstdint>
#include <cstring>

#include "lcy/bytra/websocket/close_code.hpp"
#include "lcy/bytra/websocket/detail/utf8.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{

template <typename DynamicBuffer>
message_parser<DynamicBuffer>::message_parser(role r) :
    role_(r),
    max_frame_size_(1024 * 1024),
    max_message_size_(16 * 1024 * 1024),
    state_(state::message_start),
    header_phase_(header_phase::base),
    header_have_(0),
    header_need_(2),
    fin_(false),
    masked_(false),
    frame_opcode_(opcode::continuation),
    frame_payload_len_(0),
    frame_payload_remaining_(0),
    frame_payload_offset_(0),
    message_size_(0),
    fragmented_(false),
    message_opcode_(opcode::text),
    parsed_bytes_(0)
{
    for ( int i = 0; i < 4; ++i ) {
        mask_key_[i] = 0;
    }
    for ( int i = 0; i < 14; ++i ) {
        header_[i] = 0;
    }
}

template <typename DynamicBuffer>
void message_parser<DynamicBuffer>::set_max_frame_size(std::size_t limit)
{
    max_frame_size_ = limit;
}

template <typename DynamicBuffer>
std::size_t message_parser<DynamicBuffer>::get_max_frame_size() const
{
    return max_frame_size_;
}

template <typename DynamicBuffer>
void message_parser<DynamicBuffer>::set_max_message_size(std::size_t limit)
{
    max_message_size_ = limit;
}

template <typename DynamicBuffer>
std::size_t message_parser<DynamicBuffer>::get_max_message_size() const
{
    return max_message_size_;
}

template <typename DynamicBuffer>
role message_parser<DynamicBuffer>::get_role() const
{
    return role_;
}

template <typename DynamicBuffer>
std::size_t message_parser<DynamicBuffer>::get_parsed_bytes() const
{
    return parsed_bytes_;
}

template <typename DynamicBuffer>
const control_frame& message_parser<DynamicBuffer>::get_control_frame() const
{
    return control_frame_;
}

template <typename DynamicBuffer>
void message_parser<DynamicBuffer>::reset()
{
    state_ = state::message_start;
    reset_frame_header();

    fin_ = false;
    masked_ = false;
    frame_opcode_ = opcode::continuation;
    for ( int i = 0; i < 4; ++i ) {
        mask_key_[i] = 0;
    }
    frame_payload_len_ = 0;
    frame_payload_remaining_ = 0;
    frame_payload_offset_ = 0;

    message_size_ = 0;
    fragmented_ = false;
    message_opcode_ = opcode::text;

    control_payload_.clear();
    control_frame_ = control_frame();
    parsed_bytes_ = 0;
}

template <typename DynamicBuffer>
void message_parser<DynamicBuffer>::reset_frame_header()
{
    header_phase_ = header_phase::base;
    header_have_ = 0;
    header_need_ = 2;
}

template <typename DynamicBuffer>
std::size_t message_parser<DynamicBuffer>::parse_header(const char* data,
    std::size_t size, message_type& message, lcy::system::error_code& ec)
{
    if ( state_ != state::message_start ) {
        ec = detail::make_websocket_error_code(error::invalid_state);
        return 0;
    }

    std::size_t n = parse_frame_header(data, size, message, ec);
    if ( ec != error::success ) {
        return n;
    }

    if ( frame_payload_remaining_ == 0 ) {
        finish_frame(message, ec);
        if ( ec == error::wait_more ) {
            ec = detail::make_websocket_error_code(error::success);
        }
    }

    return n;
}

template <typename DynamicBuffer>
std::size_t message_parser<DynamicBuffer>::parse_body(const char* data,
    std::size_t size, message_type& message, lcy::system::error_code& ec)
{
    if ( state_ == state::message_start ) {
        ec = detail::make_websocket_error_code(error::invalid_state);
        return 0;
    }

    std::size_t total = 0;

    for ( ;; ) {
        if ( state_ == state::frame_payload ) {
            total += parse_frame_payload(data + total, size - total,
                message, ec);

            if ( frame_payload_remaining_ != 0 ) {
                ec = detail::make_websocket_error_code(error::wait_more);
                return total;
            }

            if ( ec == error::control_frame_ready || ec == error::success ) {
                return total;
            }
            if ( ec && ec != error::wait_more ) {
                return total;
            }

            continue;
        }

        if ( state_ == state::frame_header ) {
            total += parse_frame_header(data + total, size - total,
                message, ec);
            if ( ec != error::success ) {
                return total;
            }

            if ( frame_payload_remaining_ == 0 ) {
                finish_frame(message, ec);
                if ( ec == error::control_frame_ready || ec == error::success ) {
                    return total;
                }
                if ( ec && ec != error::wait_more ) {
                    return total;
                }
            }

            continue;
        }

        ec = detail::make_websocket_error_code(error::invalid_state);
        return total;
    }
}

template <typename DynamicBuffer>
std::size_t message_parser<DynamicBuffer>::parse(const char* data,
    std::size_t size, message_type& message, lcy::system::error_code& ec)
{
    std::size_t total = 0;

    for ( ;; ) {
        if ( state_ == state::frame_payload ) {
            total += parse_frame_payload(data + total, size - total,
                message, ec);

            if ( frame_payload_remaining_ != 0 ) {
                ec = detail::make_websocket_error_code(error::wait_more);
                return total;
            }

            if ( ec == error::control_frame_ready || ec == error::success ) {
                return total;
            }
            if ( ec && ec != error::wait_more ) {
                return total;
            }

            continue;
        }

        total += parse_frame_header(data + total, size - total, message, ec);
        if ( ec != error::success ) {
            return total;
        }

        if ( frame_payload_remaining_ == 0 ) {
            finish_frame(message, ec);
            if ( ec == error::control_frame_ready || ec == error::success ) {
                return total;
            }
            if ( ec && ec != error::wait_more ) {
                return total;
            }
            continue;
        }
    }
}

template <typename DynamicBuffer>
std::size_t message_parser<DynamicBuffer>::parse_frame_header(
    const char* data, std::size_t size, message_type& message,
    lcy::system::error_code& ec)
{
    std::size_t pos = 0;

    while ( pos < size ) {
        if ( header_phase_ == header_phase::done ) {
            break;
        }

        if ( header_have_ < header_need_ ) {
            header_[header_have_] = static_cast<unsigned char>(data[pos]);
            ++header_have_;
            ++pos;
            ++parsed_bytes_;
        }

        if ( header_have_ < header_need_ ) {
            continue;
        }

        if ( header_phase_ == header_phase::base ) {
            unsigned char b1 = header_[1];
            unsigned char len7 = static_cast<unsigned char>(b1 & 0x7F);
            bool has_mask = ( b1 & 0x80 ) != 0;

            if ( len7 == 126 ) {
                header_need_ = 4;
                header_phase_ = header_phase::extended;
            } else if ( len7 == 127 ) {
                header_need_ = 10;
                header_phase_ = header_phase::extended;
            } else if ( has_mask ) {
                header_need_ = 6;
                header_phase_ = header_phase::mask;
            } else {
                header_phase_ = header_phase::done;
            }
        } else if ( header_phase_ == header_phase::extended ) {
            bool has_mask = ( header_[1] & 0x80 ) != 0;
            if ( has_mask ) {
                header_need_ += 4;
                header_phase_ = header_phase::mask;
            } else {
                header_phase_ = header_phase::done;
            }
        } else if ( header_phase_ == header_phase::mask ) {
            header_phase_ = header_phase::done;
        }
    }

    if ( header_phase_ != header_phase::done ) {
        ec = detail::make_websocket_error_code(error::wait_more);
        return pos;
    }

    if ( !decode_header(message, ec) ) {
        return pos;
    }

    return pos;
}

template <typename DynamicBuffer>
bool message_parser<DynamicBuffer>::decode_header(message_type& message,
    lcy::system::error_code& ec)
{
    unsigned char b0 = header_[0];
    unsigned char b1 = header_[1];

    fin_ = ( b0 & 0x80 ) != 0;
    unsigned char rsv = static_cast<unsigned char>(b0 & 0x70);
    opcode op = static_cast<opcode>(b0 & 0x0F);
    frame_opcode_ = op;
    masked_ = ( b1 & 0x80 ) != 0;
    unsigned char len7 = static_cast<unsigned char>(b1 & 0x7F);

    std::size_t payload_len = 0;
    std::size_t ext_len = 0;

    if ( len7 < 126 ) {
        payload_len = len7;
    } else if ( len7 == 126 ) {
        ext_len = 2;
        payload_len = ( static_cast<std::size_t>(header_[2]) << 8 )
            | static_cast<std::size_t>(header_[3]);

        if ( payload_len < 126 ) {
            ec = detail::make_websocket_error_code(error::invalid_frame);
            return false;
        }
    } else {
        ext_len = 8;

        if ( ( header_[2] & 0x80 ) != 0 ) {
            ec = detail::make_websocket_error_code(error::invalid_frame);
            return false;
        }

        std::uint64_t len64 = 0;
        for ( int i = 0; i < 8; ++i ) {
            len64 = ( len64 << 8 )
                | static_cast<std::uint64_t>(header_[2 + i]);
        }

        if ( len64 < 65536 ) {
            ec = detail::make_websocket_error_code(error::invalid_frame);
            return false;
        }

        if ( len64 > static_cast<std::uint64_t>(
                static_cast<std::size_t>(-1)) ) {
            ec = detail::make_websocket_error_code(error::frame_too_large);
            return false;
        }

        payload_len = static_cast<std::size_t>(len64);
    }

    if ( rsv != 0 ) {
        ec = detail::make_websocket_error_code(error::invalid_frame);
        return false;
    }

    if ( !is_known_opcode(op) ) {
        ec = detail::make_websocket_error_code(error::invalid_frame);
        return false;
    }

    bool control = is_control_opcode(op);

    if ( control ) {
        if ( !fin_ || len7 >= 126 || payload_len > 125 ) {
            ec = detail::make_websocket_error_code(error::invalid_frame);
            return false;
        }
    }

    if ( role_ == role::server && !masked_ ) {
        ec = detail::make_websocket_error_code(error::invalid_mask);
        return false;
    }

    if ( role_ == role::client && masked_ ) {
        ec = detail::make_websocket_error_code(error::invalid_mask);
        return false;
    }

    if ( !control && max_frame_size_ != 0
            && payload_len > max_frame_size_ ) {
        ec = detail::make_websocket_error_code(error::frame_too_large);
        return false;
    }

    if ( state_ == state::message_start ) {
        if ( op == opcode::continuation ) {
            ec = detail::make_websocket_error_code(error::invalid_frame);
            return false;
        }
    } else if ( state_ == state::frame_header ) {
        if ( !control && op != opcode::continuation ) {
            ec = detail::make_websocket_error_code(error::invalid_frame);
            return false;
        }
    } else {
        ec = detail::make_websocket_error_code(error::invalid_state);
        return false;
    }

    if ( !control && max_message_size_ != 0 ) {
        if ( message_size_ > max_message_size_
                || payload_len > max_message_size_ - message_size_ ) {
            ec = detail::make_websocket_error_code(error::message_too_large);
            return false;
        }
    }

    if ( !control && state_ == state::message_start ) {
        message_opcode_ = op;
        message_size_ = 0;
        message.set_opcode(op);
    }

    std::size_t mask_offset = 2 + ext_len;
    for ( int i = 0; i < 4; ++i ) {
        mask_key_[i] = masked_ ? header_[mask_offset + i] : 0;
    }

    frame_payload_len_ = payload_len;
    frame_payload_remaining_ = payload_len;
    frame_payload_offset_ = 0;

    if ( control ) {
        control_payload_.clear();
        control_payload_.reserve(payload_len);
    }

    state_ = state::frame_payload;
    ec = detail::make_websocket_error_code(error::success);

    return true;
}

template <typename DynamicBuffer>
std::size_t message_parser<DynamicBuffer>::parse_frame_payload(
    const char* data, std::size_t size, message_type& message,
    lcy::system::error_code& ec)
{
    std::size_t pos = 0;
    bool control = is_control_opcode(frame_opcode_);

    while ( pos < size && frame_payload_remaining_ > 0 ) {
        std::size_t take = size - pos;
        if ( take > frame_payload_remaining_ ) {
            take = frame_payload_remaining_;
        }

        if ( control ) {
            for ( std::size_t i = 0; i < take; ++i ) {
                unsigned char byte = static_cast<unsigned char>(data[pos + i]);
                if ( masked_ ) {
                    byte ^= mask_key_[( frame_payload_offset_ + i ) & 3];
                }
                control_payload_.push_back(static_cast<char>(byte));
            }
        } else {
            auto view = message.body_container().prepare(take);
            if ( masked_ ) {
                char* out = static_cast<char*>(view.data());
                for ( std::size_t i = 0; i < take; ++i ) {
                    out[i] = static_cast<char>(
                        static_cast<unsigned char>(data[pos + i])
                        ^ mask_key_[( frame_payload_offset_ + i ) & 3]);
                }
            } else {
                ::memcpy(view.data(), data + pos, take);
            }
            message.body_container().commit(take);
            message_size_ += take;
        }

        frame_payload_offset_ += take;
        frame_payload_remaining_ -= take;
        pos += take;
        parsed_bytes_ += take;
    }

    if ( frame_payload_remaining_ > 0 ) {
        ec = detail::make_websocket_error_code(error::wait_more);
        return pos;
    }

    finish_frame(message, ec);
    return pos;
}

template <typename DynamicBuffer>
void message_parser<DynamicBuffer>::finish_frame(message_type& message,
    lcy::system::error_code& ec)
{
    if ( is_control_opcode(frame_opcode_) ) {
        control_frame_.set_opcode(frame_opcode_);
        control_frame_.set_payload(control_payload_);

        if ( frame_opcode_ == opcode::close ) {
            if ( control_payload_.size() == 1 ) {
                ec = detail::make_websocket_error_code(error::invalid_frame);
                return;
            }

            if ( control_payload_.size() >= 2 ) {
                int code = ( static_cast<int>(static_cast<unsigned char>(
                        control_payload_[0])) << 8 )
                    | static_cast<int>(static_cast<unsigned char>(
                        control_payload_[1]));

                if ( !is_valid_close_code(code) ) {
                    ec = detail::make_websocket_error_code(
                        error::invalid_close_code);
                    return;
                }

                if ( !detail::utf8_valid(control_payload_.data() + 2,
                        control_payload_.size() - 2) ) {
                    ec = detail::make_websocket_error_code(
                        error::invalid_utf8);
                    return;
                }
            }
        }

        state_ = fragmented_ ? state::frame_header : state::message_start;
        reset_frame_header();
        ec = detail::make_websocket_error_code(error::control_frame_ready);
        return;
    }

    if ( fin_ ) {
        if ( message_opcode_ == opcode::text ) {
            if ( !detail::utf8_valid(
                    static_cast<const char*>(message.body_container().data()),
                    message.body_container().size()) ) {
                ec = detail::make_websocket_error_code(error::invalid_utf8);
                return;
            }
        }

        fragmented_ = false;
        message_size_ = 0;
        state_ = state::message_start;
        reset_frame_header();
        ec = detail::make_websocket_error_code(error::success);
        return;
    }

    fragmented_ = true;
    state_ = state::frame_header;
    reset_frame_header();
    ec = detail::make_websocket_error_code(error::wait_more);
}

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy
