#include <cstdint>
#include <string>

#include "lcy/bytra/websocket/close_code.hpp"
#include "lcy/bytra/websocket/detail/utf8.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
stream<StreamSocket, DynamicBuffer, MaskGenerator>::stream(
    StreamSocket& socket, role r) :
    socket_(&socket),
    role_(r),
    buffer_(),
    parser_(r),
    mask_generator_(),
    auto_pong_(true),
    auto_close_(true),
    close_sent_(false),
    close_received_(false),
    close_frame_()
{
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::set_mask_generator(
    MaskGenerator generator)
{
    mask_generator_ = std::move(generator);
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::set_max_frame_size(
    std::size_t limit)
{
    parser_.set_max_frame_size(limit);
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::
get_max_frame_size() const
{
    return parser_.get_max_frame_size();
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::set_max_message_size(
    std::size_t limit)
{
    parser_.set_max_message_size(limit);
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::
get_max_message_size() const
{
    return parser_.get_max_message_size();
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::set_auto_pong(
    bool enabled)
{
    auto_pong_ = enabled;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
bool stream<StreamSocket, DynamicBuffer, MaskGenerator>::get_auto_pong() const
{
    return auto_pong_;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::set_auto_close(
    bool enabled)
{
    auto_close_ = enabled;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
bool stream<StreamSocket, DynamicBuffer, MaskGenerator>::get_auto_close() const
{
    return auto_close_;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
role stream<StreamSocket, DynamicBuffer, MaskGenerator>::get_role() const
{
    return role_;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
close_code stream<StreamSocket, DynamicBuffer, MaskGenerator>::
get_close_code() const
{
    return close_frame_.get_close_code();
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::string stream<StreamSocket, DynamicBuffer, MaskGenerator>::
get_close_reason() const
{
    return close_frame_.get_close_reason();
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::read(
    message_type& message, lcy::system::error_code& ec)
{
    return read(message, detail::noop_control_handler(), ec);
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
template <typename ControlHandler>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::read(
    message_type& message, ControlHandler on_control,
    lcy::system::error_code& ec)
{
    if ( close_received_ ) {
        ec = detail::make_websocket_error_code(error::invalid_state);
        return 0;
    }

    message.body_container().clear();

    std::size_t total = 0;

    for ( ;; ) {
        if ( buffer_.size() == 0 ) {
            auto view = buffer_.prepare(4096);
            std::size_t n = socket_->read_some(view, ec);

            if ( ec ) {
                return total;
            }

            if ( n == 0 ) {
                ec = detail::make_websocket_error_code(error::closed);
                return total;
            }

            buffer_.commit(n);
        }

        std::size_t consumed = parser_.parse(
            static_cast<const char*>(buffer_.data()),
            buffer_.size(), message, ec);
        buffer_.consume(consumed);
        total += consumed;

        if ( ec == error::wait_more ) {
            continue;
        }

        if ( ec == error::control_frame_ready ) {
            handle_control(parser_.get_control_frame(), on_control, ec);
            if ( ec ) {
                return total;
            }
            continue;
        }

        return total;
    }
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::read(
    message_type& message)
{
    lcy::system::error_code ec;
    std::size_t n = read(message, ec);

    if ( ec ) {
        detail::throw_websocket_exception(ec,
            "lcy::bytra::websocket::stream::read");
    }

    return n;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
template <typename ControlHandler>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::read(
    message_type& message, ControlHandler on_control)
{
    lcy::system::error_code ec;
    std::size_t n = read(message, std::move(on_control), ec);

    if ( ec ) {
        detail::throw_websocket_exception(ec,
            "lcy::bytra::websocket::stream::read");
    }

    return n;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::write(
    const message_type& message, lcy::system::error_code& ec)
{
    if ( close_sent_ || close_received_ ) {
        ec = detail::make_websocket_error_code(error::invalid_state);
        return 0;
    }

    std::string frame = serialize_data_frame(message, ec);
    if ( ec ) {
        return 0;
    }

    return write_frame(frame, ec);
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::write(
    const message_type& message)
{
    lcy::system::error_code ec;
    std::size_t n = write(message, ec);

    if ( ec ) {
        detail::throw_websocket_exception(ec,
            "lcy::bytra::websocket::stream::write");
    }

    return n;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::
write_control(const control_frame& frame, lcy::system::error_code& ec)
{
    if ( close_sent_ || close_received_ ) {
        ec = detail::make_websocket_error_code(error::invalid_state);
        return 0;
    }

    return write_control_impl(frame, ec);
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::write_control(
    const control_frame& frame)
{
    lcy::system::error_code ec;
    std::size_t n = write_control(frame, ec);

    if ( ec ) {
        detail::throw_websocket_exception(ec,
            "lcy::bytra::websocket::stream::write_control");
    }

    return n;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::close(
    close_code code, const std::string& reason,
    lcy::system::error_code& ec)
{
    if ( close_sent_ ) {
        ec = detail::make_websocket_error_code(error::success);
        return 0;
    }

    if ( !is_valid_close_code(static_cast<int>(code)) ) {
        ec = detail::make_websocket_error_code(error::invalid_close_code);
        return 0;
    }

    return write_control_impl(make_close(code, reason), ec);
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::close(
    lcy::system::error_code& ec)
{
    return close(close_code::normal_closure, std::string(), ec);
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::close(
    close_code code, const std::string& reason)
{
    lcy::system::error_code ec;
    std::size_t n = close(code, reason, ec);

    if ( ec ) {
        detail::throw_websocket_exception(ec,
            "lcy::bytra::websocket::stream::close");
    }

    return n;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::close()
{
    return close(close_code::normal_closure, std::string());
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
template <typename Function>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::async_read(
    message_type& message, Function func)
{
    async_read(message, detail::noop_control_handler(), std::move(func));
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
template <typename ControlHandler, typename Function>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::async_read(
    message_type& message, ControlHandler on_control, Function func)
{
    std::make_shared<async_read_state<ControlHandler, Function> >(
        this, message, std::move(on_control), std::move(func))->start();
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
template <typename Function>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::async_write(
    const message_type& message, Function func)
{
    if ( close_sent_ || close_received_ ) {
        func(detail::make_websocket_error_code(error::invalid_state), 0);
        return;
    }

    lcy::system::error_code ec;
    std::string frame = serialize_data_frame(message, ec);
    if ( ec ) {
        func(ec, 0);
        return;
    }

    std::make_shared<async_write_state<Function> >(
        this, std::move(frame), std::move(func))->start();
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
template <typename Function>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::async_write_control(
    const control_frame& frame, Function func)
{
    if ( close_sent_ || close_received_ ) {
        func(detail::make_websocket_error_code(error::invalid_state), 0);
        return;
    }

    lcy::system::error_code ec;
    std::string bytes = serialize_control_frame(frame, ec);
    if ( ec ) {
        func(ec, 0);
        return;
    }

    if ( frame.get_opcode() == opcode::close ) {
        close_sent_ = true;
    }

    std::make_shared<async_write_state<Function> >(
        this, std::move(bytes), std::move(func))->start();
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
template <typename Function>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::async_close(
    close_code code, const std::string& reason, Function func)
{
    if ( close_sent_ ) {
        func(detail::make_websocket_error_code(error::success), 0);
        return;
    }

    if ( !is_valid_close_code(static_cast<int>(code)) ) {
        func(detail::make_websocket_error_code(error::invalid_close_code), 0);
        return;
    }

    lcy::system::error_code ec;
    std::string bytes = serialize_control_frame(
        make_close(code, reason), ec);
    if ( ec ) {
        func(ec, 0);
        return;
    }

    close_sent_ = true;

    std::make_shared<async_write_state<Function> >(
        this, std::move(bytes), std::move(func))->start();
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
template <typename Function>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::async_close(
    Function func)
{
    async_close(close_code::normal_closure, std::string(), std::move(func));
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::string stream<StreamSocket, DynamicBuffer, MaskGenerator>::
serialize_data_frame(const message_type& message,
    lcy::system::error_code& ec)
{
    opcode op = message.get_opcode();
    if ( op != opcode::text && op != opcode::binary ) {
        ec = detail::make_websocket_error_code(error::invalid_frame);
        return std::string();
    }

    std::size_t payload_size = message.body_container().size();
    if ( parser_.get_max_frame_size() != 0
            && payload_size > parser_.get_max_frame_size() ) {
        ec = detail::make_websocket_error_code(error::frame_too_large);
        return std::string();
    }

    bool masked = ( role_ == role::client );
    std::string frame;
    frame.reserve(payload_size + 14);

    frame.push_back(static_cast<char>(
        0x80 | static_cast<unsigned char>(op)));

    unsigned char length_flag = masked ? 0x80 : 0x00;

    if ( payload_size < 126 ) {
        frame.push_back(static_cast<char>(
            length_flag | static_cast<unsigned char>(payload_size)));
    } else if ( payload_size <= 0xFFFF ) {
        frame.push_back(static_cast<char>(length_flag | 126));
        frame.push_back(static_cast<char>(
            ( payload_size >> 8 ) & 0xFF ));
        frame.push_back(static_cast<char>(
            payload_size & 0xFF ));
    } else {
        frame.push_back(static_cast<char>(length_flag | 127));
        std::uint64_t length = static_cast<std::uint64_t>(payload_size);
        for ( int i = 7; i >= 0; --i ) {
            frame.push_back(static_cast<char>(
                ( length >> ( i * 8 ) ) & 0xFF ));
        }
    }

    unsigned char mask_key[4] = { 0, 0, 0, 0 };

    if ( masked ) {
        std::uint32_t mask = next_mask();
        mask_key[0] = static_cast<unsigned char>(( mask >> 24 ) & 0xFF);
        mask_key[1] = static_cast<unsigned char>(( mask >> 16 ) & 0xFF);
        mask_key[2] = static_cast<unsigned char>(( mask >> 8 ) & 0xFF);
        mask_key[3] = static_cast<unsigned char>(mask & 0xFF);

        frame.append(reinterpret_cast<const char*>(mask_key), 4);
    }

    const char* payload = static_cast<const char*>(
        message.body_container().data());

    if ( masked ) {
        for ( std::size_t i = 0; i < payload_size; ++i ) {
            frame.push_back(static_cast<char>(
                static_cast<unsigned char>(payload[i])
                ^ mask_key[i & 3]));
        }
    } else {
        frame.append(payload, payload_size);
    }

    ec = detail::make_websocket_error_code(error::success);
    return frame;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::string stream<StreamSocket, DynamicBuffer, MaskGenerator>::
serialize_control_frame(const control_frame& frame,
    lcy::system::error_code& ec)
{
    opcode op = frame.get_opcode();
    if ( op != opcode::ping && op != opcode::pong
            && op != opcode::close ) {
        ec = detail::make_websocket_error_code(error::invalid_frame);
        return std::string();
    }

    const std::string& payload = frame.get_payload();
    if ( payload.size() > 125 ) {
        ec = detail::make_websocket_error_code(error::invalid_frame);
        return std::string();
    }

    if ( op == opcode::close ) {
        if ( payload.size() == 1 ) {
            ec = detail::make_websocket_error_code(error::invalid_frame);
            return std::string();
        }

        if ( payload.size() >= 2 ) {
            int code = ( static_cast<int>(
                    static_cast<unsigned char>(payload[0])) << 8 )
                | static_cast<int>(
                    static_cast<unsigned char>(payload[1]));

            if ( !is_valid_close_code(code) ) {
                ec = detail::make_websocket_error_code(
                    error::invalid_close_code);
                return std::string();
            }

            if ( !detail::utf8_valid(payload.data() + 2,
                    payload.size() - 2) ) {
                ec = detail::make_websocket_error_code(error::invalid_utf8);
                return std::string();
            }
        }
    }

    bool masked = ( role_ == role::client );
    unsigned char mask_key[4] = { 0, 0, 0, 0 };

    std::string bytes;
    bytes.reserve(payload.size() + 8);
    bytes.push_back(static_cast<char>(
        0x80 | static_cast<unsigned char>(op)));
    bytes.push_back(static_cast<char>(
        ( masked ? 0x80 : 0x00 )
        | static_cast<unsigned char>(payload.size())));

    if ( masked ) {
        std::uint32_t mask = next_mask();
        mask_key[0] = static_cast<unsigned char>(( mask >> 24 ) & 0xFF);
        mask_key[1] = static_cast<unsigned char>(( mask >> 16 ) & 0xFF);
        mask_key[2] = static_cast<unsigned char>(( mask >> 8 ) & 0xFF);
        mask_key[3] = static_cast<unsigned char>(mask & 0xFF);

        bytes.append(reinterpret_cast<const char*>(mask_key), 4);

        for ( std::size_t i = 0; i < payload.size(); ++i ) {
            bytes.push_back(static_cast<char>(
                static_cast<unsigned char>(payload[i])
                ^ mask_key[i & 3]));
        }
    } else {
        bytes += payload;
    }

    ec = detail::make_websocket_error_code(error::success);
    return bytes;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::uint32_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::next_mask()
{
    return static_cast<std::uint32_t>(mask_generator_());
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::write_frame(
    const std::string& frame, lcy::system::error_code& ec)
{
    lcy::asio::const_buffer_view view =
        lcy::asio::buffer_view(frame.data(), frame.size());

    std::size_t total = 0;

    for ( ;; ) {
        std::size_t n = socket_->write_some(view, ec);

        if ( ec ) {
            return total;
        }

        total += n;

        if ( n >= view.length() ) {
            return total;
        }

        if ( n == 0 ) {
            ec = detail::make_websocket_error_code(error::closed);
            return total;
        }

        view += n;
    }
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
std::size_t stream<StreamSocket, DynamicBuffer, MaskGenerator>::
write_control_impl(const control_frame& frame, lcy::system::error_code& ec)
{
    if ( close_sent_ ) {
        ec = detail::make_websocket_error_code(error::invalid_state);
        return 0;
    }

    std::string bytes = serialize_control_frame(frame, ec);
    if ( ec ) {
        return 0;
    }

    std::size_t n = write_frame(bytes, ec);

    if ( !ec && frame.get_opcode() == opcode::close ) {
        close_sent_ = true;
    }

    return n;
}

template <typename StreamSocket, typename DynamicBuffer, typename MaskGenerator>
template <typename ControlHandler>
void stream<StreamSocket, DynamicBuffer, MaskGenerator>::handle_control(
    const control_frame& frame, ControlHandler& on_control,
    lcy::system::error_code& ec)
{
    on_control(frame);
    ec = detail::make_websocket_error_code(error::success);

    if ( frame.get_opcode() == opcode::ping ) {
        if ( auto_pong_ && !close_sent_ ) {
            write_control_impl(make_pong(frame), ec);
        }
        return;
    }

    if ( frame.get_opcode() == opcode::close ) {
        if ( auto_close_ && !close_sent_ ) {
            if ( frame.has_close_code() ) {
                write_control_impl(
                    make_close(frame.get_close_code(), std::string()), ec);
            } else {
                write_control_impl(make_close(), ec);
            }
        }

        close_frame_ = frame;
        close_received_ = true;

        if ( !ec ) {
            ec = detail::make_websocket_error_code(error::closed);
        }
        return;
    }
}

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy
