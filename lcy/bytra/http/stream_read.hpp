#ifndef _LCY_BYTRA_HTTP_STREAM_READ_HPP_
#define _LCY_BYTRA_HTTP_STREAM_READ_HPP_

#include <cstddef>
#include <functional>
#include <memory>
#include <utility>

#include "lcy/system/error.hpp"
#include "lcy/asio/stream_read.hpp"
#include "lcy/bytra/flat_buffer.hpp"
#include "lcy/bytra/http/error.hpp"
#include "lcy/bytra/http/request_parser.hpp"
#include "lcy/bytra/http/response_parser.hpp"
#include "lcy/bytra/http/detail/throw_http_exception.hpp"

namespace lcy
{
namespace bytra
{
namespace http
{

namespace detail
{

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename HttpParser,
    typename Message,
    typename Function
>
class async_parse_state :
    public std::enable_shared_from_this<
        async_parse_state<
            StreamSocket,
            DynamicBuffer,
            HttpParser,
            Message,
            Function
        >
    >
{
public:
    typedef StreamSocket stream_socket_type;
    typedef DynamicBuffer dynamic_buffer_type;
    typedef HttpParser http_parser_type;
    typedef Message message_type;
    typedef Function read_func_type;

public:
    enum mode { header, body, full };

    async_parse_state(stream_socket_type& stream_socket,
        dynamic_buffer_type& buffer, http_parser_type& parser,
        message_type& message, read_func_type func, mode m) :
        stream_socket_(&stream_socket),
        buffer_(&buffer),
        parser_(&parser),
        message_(&message),
        func_(std::move(func)),
        mode_(m),
        parsed_bytes_(0) {}

    void do_parse()
    {
        for ( ;; ) {
            if ( !buffer_->size() ) {
                break;
            }

            std::size_t consumed = 0;
            lcy::system::error_code pec;
            const char* data = static_cast<const char*>(buffer_->data());
            const std::size_t size = buffer_->size();

            if ( mode_ == mode::header ) {
                consumed = parser_->parse_header(data, size, *message_, pec);
            } else if ( mode_ == mode::body ) {
                consumed = parser_->parse_body(data, size, *message_, pec);
            } else {
                consumed = parser_->parse(data, size, *message_, pec);
            }

            if ( consumed > 0 ) {
                buffer_->consume(consumed);
            }
            parsed_bytes_ += consumed;

            if ( pec != lcy::bytra::http::error::wait_more ) {
                func_(pec, parsed_bytes_);
                return;
            }

            if ( consumed == 0 ) {
                break;
            }
        }

        auto self = this->shared_from_this();
        auto view = buffer_->prepare(4096);

        stream_socket_->async_read_some(view, std::bind(
            &async_parse_state::on_read_func, self,
                std::placeholders::_1, std::placeholders::_2));
    }

private:
    void on_read_func(lcy::system::error_code ec,
        std::size_t bytes_transferred)
    {
        if ( ec ) {
            func_(ec, parsed_bytes_);
            return;
        }

        buffer_->commit(bytes_transferred);
        do_parse();
    }

private:
    stream_socket_type* stream_socket_;
    dynamic_buffer_type* buffer_;
    http_parser_type* parser_;
    message_type* message_;
    read_func_type func_;
    mode mode_;
    std::size_t parsed_bytes_;
};

}   // namespace detail

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename HttpParser,
    typename Message
>
std::size_t read_header(StreamSocket& stream_socket,
    DynamicBuffer& buffer, HttpParser& parser,
    Message& message, lcy::system::error_code& ec)
{
    std::size_t parsed_bytes = 0;

    for ( ;; ) {
        std::size_t n = parser.parse_header(static_cast<const char*>(
            buffer.data()), buffer.size(), message, ec);

        parsed_bytes += n;
        buffer.consume(n);

        if ( ec != lcy::bytra::http::error::wait_more ) {
            break;
        }

        auto view = buffer.prepare(4096);
        n = stream_socket.read_some(view, ec);
        if ( ec ) {
            break;
        }

        buffer.commit(n);
    }

    return parsed_bytes;
}

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename HttpParser,
    typename Message
>
std::size_t read_body(StreamSocket& stream_socket,
    DynamicBuffer& buffer, HttpParser& parser,
    Message& message, lcy::system::error_code& ec)
{
    std::size_t parsed_bytes = 0;

    for ( ;; ) {
        std::size_t n = parser.parse_body(static_cast<const char*>(
            buffer.data()), buffer.size(), message, ec);

        parsed_bytes += n;
        buffer.consume(n);

        if ( ec != lcy::bytra::http::error::wait_more ) {
            break;
        }

        auto view = buffer.prepare(4096);
        n = stream_socket.read_some(view, ec);
        if ( ec ) {
            break;
        }

        buffer.commit(n);
    }

    return parsed_bytes;
}

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename HttpParser,
    typename Message
>
std::size_t read(StreamSocket& stream_socket,
    DynamicBuffer& buffer, HttpParser& parser,
    Message& message, lcy::system::error_code& ec)
{
    std::size_t parsed_bytes = 0;

    for ( ;; ) {
        std::size_t n = parser.parse(static_cast<const char*>(
            buffer.data()), buffer.size(), message, ec);

        parsed_bytes += n;
        buffer.consume(n);

        if ( ec != lcy::bytra::http::error::wait_more ) {
            break;
        }

        auto view = buffer.prepare(4096);
        n = stream_socket.read_some(view, ec);
        if ( ec ) {
            break;
        }

        buffer.commit(n);
    }

    return parsed_bytes;
}

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename HttpParser,
    typename Message
>
std::size_t read_header(StreamSocket& stream_socket,
    DynamicBuffer& buffer, HttpParser& parser, Message& message)
{
    lcy::system::error_code ec;
    std::size_t n = read_header(stream_socket, buffer, parser, message, ec);
    if ( ec ) {
        detail::throw_http_exception(ec, "lcy::bytra::http::read_header");
    }

    return n;
}

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename HttpParser,
    typename Message
>
std::size_t read_body(StreamSocket& stream_socket,
    DynamicBuffer& buffer, HttpParser& parser, Message& message)
{
    lcy::system::error_code ec;
    std::size_t n = read_body(stream_socket, buffer, parser, message, ec);
    if ( ec ) {
        detail::throw_http_exception(ec, "lcy::bytra::http::read_body");
    }

     return n;
}

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename HttpParser,
    typename Message
>
std::size_t read(StreamSocket& stream_socket,
    DynamicBuffer& buffer, HttpParser& parser, Message& message)
{
    lcy::system::error_code ec;
    std::size_t n = read(stream_socket, buffer, parser, message, ec);
    if ( ec ) {
        detail::throw_http_exception(ec, "lcy::bytra::http::read");
    }

    return n;
}

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename HttpParser,
    typename Message,
    typename Function
>
void async_read_header(StreamSocket& stream_socket,
    DynamicBuffer& buffer, HttpParser& parser, Message& message, Function func)
{
    std::make_shared<detail::async_parse_state<
        StreamSocket,
        DynamicBuffer,
        HttpParser,
        Message,
        Function
    > >(stream_socket, buffer, parser, message,
        std::move(func),
        detail::async_parse_state<
            StreamSocket,
            DynamicBuffer,
            HttpParser,
            Message,
            Function
        >::mode::header)->do_parse();
}

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename HttpParser,
    typename Message,
    typename Function
>
void async_read_body(StreamSocket& stream_socket,
    DynamicBuffer& buffer, HttpParser& parser, Message& message, Function func)
{
    std::make_shared<detail::async_parse_state<
        StreamSocket,
        DynamicBuffer,
        HttpParser,
        Message,
        Function
    > >(stream_socket, buffer, parser, message,
        std::move(func),
        detail::async_parse_state<
            StreamSocket,
            DynamicBuffer,
            HttpParser,
            Message,
            Function
        >::mode::body)->do_parse();
}

template <
    typename StreamSocket,
    typename DynamicBuffer,
    typename HttpParser,
    typename Message,
    typename Function
>
void async_read(StreamSocket& stream_socket,
    DynamicBuffer& buffer, HttpParser& parser, Message& message, Function func)
{
    std::make_shared<detail::async_parse_state<
        StreamSocket,
        DynamicBuffer,
        HttpParser,
        Message,
        Function
    > >(stream_socket, buffer, parser, message,
        std::move(func),
        detail::async_parse_state<
            StreamSocket,
            DynamicBuffer,
            HttpParser,
            Message,
            Function
        >::mode::full)->do_parse();
}

}   // namespace http
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_HTTP_STREAM_READ_HPP_