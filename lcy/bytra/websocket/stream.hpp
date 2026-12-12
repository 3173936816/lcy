#ifndef _LCY_BYTRA_WEBSOCKET_STREAM_HPP_
#define _LCY_BYTRA_WEBSOCKET_STREAM_HPP_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "lcy/noncopyable.hpp"
#include "lcy/system/error.hpp"
#include "lcy/asio/buffer_view.hpp"
#include "lcy/bytra/websocket/role.hpp"
#include "lcy/bytra/websocket/opcode.hpp"
#include "lcy/bytra/websocket/close_code.hpp"
#include "lcy/bytra/websocket/control_frame.hpp"
#include "lcy/bytra/websocket/message.hpp"
#include "lcy/bytra/websocket/message_parser.hpp"
#include "lcy/bytra/websocket/error.hpp"
#include "lcy/bytra/websocket/detail/error.hpp"
#include "lcy/bytra/websocket/detail/noop_control_handler.hpp"
#include "lcy/bytra/websocket/detail/random_mask_generator.hpp"
#include "lcy/bytra/websocket/detail/throw_websocket_exception.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename MaskGenerator = detail::random_mask_generator
>
class stream :
    private noncopyable
{
public:
    typedef DynamicBuffer dynamic_buffer_type;
    typedef message<DynamicBuffer> message_type;

public:
    inline stream(StreamSocket& socket, role r);

    inline void set_mask_generator(MaskGenerator generator);

    inline void set_max_frame_size(std::size_t limit);
    inline void set_max_message_size(std::size_t limit);

    inline void set_auto_pong(bool enabled);
    inline void set_auto_close(bool enabled);

    inline close_code get_close_code() const;
    inline std::string get_close_reason() const;

    inline std::size_t read(message_type& message,
        lcy::system::error_code& ec);
    template <typename ControlHandler>
    inline std::size_t read(message_type& message, ControlHandler on_control,
        lcy::system::error_code& ec);
    inline std::size_t read(message_type& message);
    template <typename ControlHandler>
    inline std::size_t read(message_type& message, ControlHandler on_control);

    inline std::size_t write(const message_type& message,
        lcy::system::error_code& ec);
    inline std::size_t write(const message_type& message);

    inline std::size_t write_control(const control_frame& frame,
        lcy::system::error_code& ec);
    inline std::size_t write_control(const control_frame& frame);

    inline std::size_t close(close_code code, const std::string& reason,
        lcy::system::error_code& ec);
    inline std::size_t close(lcy::system::error_code& ec);
    inline std::size_t close(close_code code, const std::string& reason);
    inline std::size_t close();

    template <typename Function>
    inline void async_read(message_type& message, Function func);
    template <typename ControlHandler, typename Function>
    inline void async_read(message_type& message, ControlHandler on_control,
        Function func);

    template <typename Function>
    inline void async_write(const message_type& message, Function func);

    template <typename Function>
    inline void async_write_control(const control_frame& frame, Function func);

    template <typename Function>
    inline void async_close(close_code code, const std::string& reason,
        Function func);
    template <typename Function>
    inline void async_close(Function func);

private:
    inline std::string serialize_data_frame(const message_type& message,
        lcy::system::error_code& ec);
    inline std::string serialize_control_frame(const control_frame& frame,
        lcy::system::error_code& ec);
    inline std::uint32_t next_mask();
    inline std::size_t write_frame(const std::string& frame,
        lcy::system::error_code& ec);
    inline std::size_t write_control_impl(const control_frame& frame,
        lcy::system::error_code& ec);
    template <typename ControlHandler>
    inline void handle_control(const control_frame& frame,
        ControlHandler& on_control, lcy::system::error_code& ec);

private:
    template <typename ControlHandler, typename Function>
    class async_read_state :
        public std::enable_shared_from_this<
            async_read_state<ControlHandler, Function>
        >
    {
    public:
        async_read_state(stream* owner, message_type& message,
            ControlHandler on_control, Function func) :
            owner_(owner),
            message_(&message),
            on_control_(std::move(on_control)),
            func_(std::move(func)),
            total_(0),
            closing_(false),
            finished_(false) {}

        void start()
        {
            if ( owner_->close_received_ ) {
                finish(detail::make_websocket_error_code(
                    error::invalid_state));
                return;
            }

            message_->body_container().clear();
            do_parse();
        }

    private:
        void do_parse()
        {
            for ( ;; ) {
                if ( owner_->buffer_.size() == 0 ) {
                    do_read_some();
                    return;
                }

                lcy::system::error_code ec;
                std::size_t n = owner_->parser_.parse(
                    static_cast<const char*>(owner_->buffer_.data()),
                    owner_->buffer_.size(), *message_, ec);
                owner_->buffer_.consume(n);
                total_ += n;

                if ( ec == error::wait_more ) {
                    if ( n == 0 || owner_->buffer_.size() == 0 ) {
                        do_read_some();
                        return;
                    }
                    continue;
                }

                if ( ec == error::control_frame_ready ) {
                    handle_control(owner_->parser_.get_control_frame());
                    return;
                }

                finish(ec);
                return;
            }
        }

        void do_read_some()
        {
            auto self = this->shared_from_this();
            auto view = owner_->buffer_.prepare(4096);

            owner_->socket_->async_read_some(view, std::bind(
                &async_read_state::on_read_some, self,
                std::placeholders::_1, std::placeholders::_2));
        }

        void on_read_some(lcy::system::error_code ec,
            std::size_t bytes_transferred)
        {
            if ( ec ) {
                finish(ec);
                return;
            }

            if ( bytes_transferred == 0 ) {
                finish(detail::make_websocket_error_code(error::closed));
                return;
            }

            owner_->buffer_.commit(bytes_transferred);
            do_parse();
        }

        void handle_control(const control_frame& frame)
        {
            on_control_(frame);

            if ( frame.get_opcode() == opcode::ping ) {
                if ( owner_->auto_pong_ && !owner_->close_sent_ ) {
                    lcy::system::error_code ec;
                    pending_write_ = owner_->serialize_control_frame(
                        make_pong(frame), ec);
                    if ( ec ) {
                        finish(ec);
                        return;
                    }

                    closing_ = false;
                    do_control_write();
                    return;
                }

                do_parse();
                return;
            }

            if ( frame.get_opcode() == opcode::close ) {
                owner_->close_frame_ = frame;

                if ( owner_->auto_close_ && !owner_->close_sent_ ) {
                    control_frame echo = frame.has_close_code()
                        ? make_close(frame.get_close_code(), std::string())
                        : make_close();

                    lcy::system::error_code ec;
                    pending_write_ = owner_->serialize_control_frame(
                        echo, ec);
                    if ( ec ) {
                        finish(ec);
                        return;
                    }

                    owner_->close_sent_ = true;
                    closing_ = true;
                    do_control_write();
                    return;
                }

                owner_->close_received_ = true;
                finish(detail::make_websocket_error_code(error::closed));
                return;
            }

            do_parse();
        }

        void do_control_write()
        {
            control_view_ = lcy::asio::buffer_view(
                pending_write_.data(), pending_write_.size());
            do_control_write_some();
        }

        void do_control_write_some()
        {
            auto self = this->shared_from_this();

            owner_->socket_->async_write_some(control_view_, std::bind(
                &async_read_state::on_control_write, self,
                std::placeholders::_1, std::placeholders::_2));
        }

        void on_control_write(lcy::system::error_code ec,
            std::size_t bytes_transferred)
        {
            if ( ec ) {
                finish(ec);
                return;
            }

            if ( bytes_transferred < control_view_.length()
                    && bytes_transferred > 0 ) {
                control_view_ += bytes_transferred;
                do_control_write_some();
                return;
            }

            if ( bytes_transferred < control_view_.length() ) {
                finish(detail::make_websocket_error_code(error::closed));
                return;
            }

            if ( closing_ ) {
                owner_->close_received_ = true;
                finish(detail::make_websocket_error_code(error::closed));
                return;
            }

            do_parse();
        }

        void finish(lcy::system::error_code ec)
        {
            if ( finished_ ) {
                return;
            }
            finished_ = true;
            func_(ec, total_);
        }

    private:
        stream* owner_;
        message_type* message_;
        ControlHandler on_control_;
        Function func_;
        std::size_t total_;
        std::string pending_write_;
        lcy::asio::const_buffer_view control_view_;
        bool closing_;
        bool finished_;
    };

    template <typename Function>
    struct close_write_handler
    {
        close_write_handler(stream* owner, Function func) :
            owner_(owner),
            func_(std::move(func)) {}

        void operator()(lcy::system::error_code ec,
            std::size_t bytes_transferred)
        {
            if ( ec ) {
                owner_->close_sent_ = false;
            }

            func_(ec, bytes_transferred);
        }

    private:
        stream* owner_;
        Function func_;
    };

    template <typename Function>
    class async_write_state :
        public std::enable_shared_from_this<async_write_state<Function> >
    {
    public:
        async_write_state(stream* owner, std::string frame, Function func) :
            owner_(owner),
            frame_(std::move(frame)),
            func_(std::move(func)),
            view_(),
            total_(0) {}

        void start()
        {
            view_ = lcy::asio::buffer_view(frame_.data(), frame_.size());
            do_write();
        }

    private:
        void do_write()
        {
            auto self = this->shared_from_this();

            owner_->socket_->async_write_some(view_, std::bind(
                &async_write_state::on_write, self,
                std::placeholders::_1, std::placeholders::_2));
        }

        void on_write(lcy::system::error_code ec,
            std::size_t bytes_transferred)
        {
            if ( ec ) {
                func_(ec, total_);
                return;
            }

            total_ += bytes_transferred;

            if ( bytes_transferred >= view_.length() ) {
                func_(ec, total_);
                return;
            }

            if ( bytes_transferred == 0 ) {
                func_(detail::make_websocket_error_code(error::closed),
                    total_);
                return;
            }

            view_ += bytes_transferred;
            do_write();
        }

    private:
        stream* owner_;
        std::string frame_;
        Function func_;
        lcy::asio::const_buffer_view view_;
        std::size_t total_;
    };

private:
    StreamSocket* socket_;
    role role_;
    DynamicBuffer buffer_;
    message_parser<DynamicBuffer> parser_;
    MaskGenerator mask_generator_;
    bool auto_pong_;
    bool auto_close_;
    bool close_sent_;
    bool close_received_;
    control_frame close_frame_;
};

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#include "lcy/bytra/websocket/detail/impl/stream.ipp"

#endif  // _LCY_BYTRA_WEBSOCKET_STREAM_HPP_
