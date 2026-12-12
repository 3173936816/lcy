#ifndef _LCY_ASIO_STREAM_READ_HPP_
#define _LCY_ASIO_STREAM_READ_HPP_

#include <memory>
#include <functional>

#include "lcy/system/error.hpp"
#include "lcy/asio/detail/throw_asio_exception.hpp"

namespace lcy
{
namespace asio
{

namespace detail
{

template <
    typename StreamSocket,
    typename MutableBufferView,
    typename Function
>
class async_read_state :
    public std::enable_shared_from_this<
        async_read_state<
            StreamSocket,
            MutableBufferView,
            Function
        >
    >
{
public:
    typedef StreamSocket stream_socket_type;
    typedef MutableBufferView mutable_buffer_view_type;
    typedef Function read_func_type;

public:
    async_read_state(stream_socket_type& stream_socket,
        mutable_buffer_view_type view, read_func_type func) :
        stream_socket_(&stream_socket),
        view_(view),
        func_(std::move(func)),
        total_bytes_transferred_(0) {}

    void do_read()
    {
        auto self = this->shared_from_this();

        stream_socket_->async_read_some(view_, std::bind(
            &async_read_state::on_read_func, self,
                std::placeholders::_1, std::placeholders::_2));
    }

private:
    void on_read_func(lcy::system::error_code ec,
        std::size_t bytes_transferred)
    {
        if ( ec ) {
            func_(ec, total_bytes_transferred_);
            return;
        }

        total_bytes_transferred_ += bytes_transferred;

        if ( bytes_transferred >= view_.length() ) {
            func_(ec, total_bytes_transferred_);
            return;
        }

        view_ += bytes_transferred;
        do_read();
    }

private:
    stream_socket_type* stream_socket_;
    mutable_buffer_view_type view_;
    read_func_type func_;
    std::size_t total_bytes_transferred_;
};

}   // namespace detail


template <
    typename StreamSocket,
    typename MutableBufferView
>
std::size_t read(StreamSocket& stream_socket,
    MutableBufferView view, lcy::system::error_code& ec)
{
    std::size_t total = 0;

    for ( ;; ) {
        std::size_t n = stream_socket.read_some(view, ec);

        if ( ec ) {
            break;
        }

        total += n;
        if ( n >= view.length() ) {
            break;
        }

        view += n;
    }

    return total;
}

template <
    typename StreamSocket,
    typename MutableBufferView
>
std::size_t read(StreamSocket& stream_socket, MutableBufferView view)
{
    lcy::system::error_code ec;
    std::size_t n = read(stream_socket, view, ec);
    if ( ec ) {
        detail::throw_asio_exception(ec, "lcy::asio::read");
    }

    return n;
}

template <
    typename StreamSocket,
    typename MutableBufferView,
    typename Function
>
void async_read(StreamSocket& stream_socket,
    MutableBufferView view, Function func)
{
    std::make_shared<detail::async_read_state<
        StreamSocket,
        MutableBufferView,
        Function
    > >(stream_socket, view, std::move(func))->do_read();
}

}   // namespace asio
}   // namespace lcy

#endif  // _LCY_ASIO_STREAM_READ_HPP_
