#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "lcy/asio/io_context.hpp"
#include "lcy/asio/ip/tcp.hpp"
#include "lcy/asio/socket_option.hpp"
#include "lcy/asio/buffer_view.hpp"

#include "lcy/bytra/flat_buffer.hpp"
#include "lcy/bytra/http/request.hpp"
#include "lcy/bytra/http/response.hpp"
#include "lcy/bytra/http/request_parser.hpp"
#include "lcy/bytra/http/response_parser.hpp"
#include "lcy/bytra/http/stream_read.hpp"
#include "lcy/bytra/http/stream_write.hpp"

#include "lcy/bytra/websocket/handshake.hpp"
#include "lcy/bytra/websocket/message.hpp"
#include "lcy/bytra/websocket/control_frame.hpp"
#include "lcy/bytra/websocket/stream.hpp"

namespace {

typedef lcy::bytra::flat_buffer flat_buffer;
typedef lcy::bytra::websocket::stream<
    lcy::asio::ip::tcp::socket, flat_buffer> ws_stream;
typedef lcy::bytra::websocket::message<flat_buffer> ws_message;

void expect_true(bool cond, const char* msg)
{
    if ( !cond ) {
        std::cerr << "FAIL: " << msg << "\n";
        std::abort();
    }
}

std::string buf_str(const flat_buffer& buffer)
{
    return std::string(static_cast<const char*>(buffer.data()),
        buffer.size());
}

void set_body(ws_message& message, const std::string& body)
{
    auto view = message.body_container().prepare(body.size());
    if ( !body.empty() ) {
        std::memcpy(view.data(), body.data(), body.size());
    }
    message.body_container().commit(body.size());
}

class ws_connection :
    public std::enable_shared_from_this<ws_connection>
{
public:
    explicit ws_connection(lcy::asio::io_context& ioc) : socket_(ioc) {}

    lcy::asio::ip::tcp::socket& socket()
    {
        return socket_;
    }

    void start()
    {
        do_read_request();
    }

private:
    void do_read_request()
    {
        auto self = shared_from_this();

        lcy::bytra::http::async_read(socket_, buffer_, request_parser_,
            request_,
            [self, this](lcy::system::error_code ec, std::size_t) {
                if ( ec ) {
                    return;
                }

                std::string selected;
                lcy::bytra::websocket::make_upgrade_response(
                    request_, response_, { "chat" }, selected, ec);

                if ( ec ) {
                    return;
                }

                lcy::bytra::http::async_write(socket_, response_,
                    [self, this](lcy::system::error_code ec2, std::size_t) {
                        if ( ec2 ) {
                            return;
                        }

                        ws_.reset(new ws_stream(socket_,
                            lcy::bytra::websocket::role::server));
                        do_read_message();
                    });
            });
    }

    void do_read_message()
    {
        auto self = shared_from_this();

        ws_->async_read(message_,
            [self, this](lcy::system::error_code ec, std::size_t) {
                if ( ec ) {
                    return;
                }

                ws_->async_write(message_,
                    [self, this](lcy::system::error_code ec2,
                        std::size_t) {
                        if ( !ec2 ) {
                            do_read_message();
                        }
                    });
            });
    }

private:
    lcy::asio::ip::tcp::socket socket_;
    flat_buffer buffer_;
    lcy::bytra::http::request_parser<flat_buffer> request_parser_;
    lcy::bytra::http::request<flat_buffer> request_;
    lcy::bytra::http::response<flat_buffer> response_;
    std::shared_ptr<ws_stream> ws_;
    ws_message message_;
};

class ws_server
{
public:
    ws_server(lcy::asio::io_context& ioc,
        lcy::asio::ip::tcp::endpoint ep) :
        ioc_(ioc), acceptor_(ioc, ep,
            lcy::asio::socket_option::reuse_address(1)) {}

    void do_accept()
    {
        auto conn = std::make_shared<ws_connection>(ioc_);
        auto remote = std::make_shared<lcy::asio::ip::tcp::endpoint>();

        acceptor_.async_accept(conn->socket(), *remote,
            [conn, remote, this](lcy::system::error_code ec) {
                if ( ec ) {
                    return;
                }

                conn->start();
                do_accept();
            });
    }

private:
    lcy::asio::io_context& ioc_;
    lcy::asio::ip::tcp::acceptor acceptor_;
};

}   // namespace

int main()
{
    lcy::asio::io_context ioc(4);
    lcy::asio::ip::tcp::endpoint listen_endpoint(
        lcy::asio::ip::tcp::v4(), 19961);

    ws_server server(ioc, listen_endpoint);
    server.do_accept();

    std::vector<std::thread> runners;
    for ( int i = 0; i < 4; ++i ) {
        runners.emplace_back([&ioc]() { ioc.run(); });
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    lcy::asio::ip::tcp::socket socket(ioc);
    lcy::system::error_code ec;

    socket.open(lcy::asio::ip::tcp::v4(), ec);
    expect_true(!ec, "socket open");

    socket.connect(
        lcy::asio::ip::tcp::endpoint("127.0.0.1", 19961), ec);
    expect_true(!ec, "socket connect");

    lcy::bytra::http::request<flat_buffer> request;
    lcy::bytra::websocket::make_upgrade_request(request, "/chat",
        "127.0.0.1", { "chat" }, "dGhlIHNhbXBsZSBub25jZQ==", ec);
    expect_true(!ec, "upgrade request built");

    lcy::bytra::http::write(socket, request, ec);
    expect_true(!ec, "upgrade request written");

    flat_buffer buffer;
    lcy::bytra::http::response_parser<flat_buffer> response_parser;
    lcy::bytra::http::response<flat_buffer> response;

    lcy::bytra::http::read(socket, buffer, response_parser, response, ec);
    expect_true(!ec, "upgrade response read");

    std::string selected;
    lcy::bytra::websocket::verify_upgrade_response(request, response,
        selected, ec);
    expect_true(!ec, "upgrade response verified");
    expect_true(selected == "chat", "subprotocol selected");

    ws_stream ws(socket, lcy::bytra::websocket::role::client);

    ws_message text(lcy::bytra::websocket::opcode::text);
    set_body(text, "hello");
    ws.write(text, ec);
    expect_true(!ec, "text written");

    ws_message text_echo;
    ws.read(text_echo, ec);
    expect_true(!ec, "text echo read");
    expect_true(buf_str(text_echo.body_container()) == "hello",
        "text echo body");

    ws_message binary(lcy::bytra::websocket::opcode::binary);
    set_body(binary, std::string("\x00\x01\x02", 3));
    ws.write(binary, ec);
    expect_true(!ec, "binary written");

    ws_message binary_echo;
    ws.read(binary_echo, ec);
    expect_true(!ec, "binary echo read");
    expect_true(binary_echo.get_opcode()
        == lcy::bytra::websocket::opcode::binary, "binary opcode");
    expect_true(binary_echo.body_container().size() == 3, "binary size");

    lcy::bytra::websocket::control_frame ping;
    lcy::bytra::websocket::make_ping("p", ping);
    ws.write_control(ping, ec);
    expect_true(!ec, "ping written");

    ws_message after(lcy::bytra::websocket::opcode::text);
    set_body(after, "after");
    ws.write(after, ec);
    expect_true(!ec, "after written");

    int pongs = 0;
    ws_message after_echo;
    ws.read(after_echo,
        [&pongs](const lcy::bytra::websocket::control_frame& frame) {
            if ( frame.get_opcode()
                    == lcy::bytra::websocket::opcode::pong ) {
                ++pongs;
            }
        }, ec);
    expect_true(!ec, "after echo read");
    expect_true(buf_str(after_echo.body_container()) == "after",
        "after echo body");
    expect_true(pongs == 1, "pong received");

    ws.close(lcy::bytra::websocket::close_code::normal_closure, "", ec);
    expect_true(!ec, "close written");

    ws_message close_in;
    ws.read(close_in, ec);
    expect_true(static_cast<int>(ec)
        == static_cast<int>(lcy::bytra::websocket::error::closed),
        "close handshake completed");

    socket.close();
    ioc.stop();

    for ( std::size_t i = 0; i < runners.size(); ++i ) {
        runners[i].join();
    }

    std::cout << "\nwebsocket tcp end to end passed\n";
    return 0;
}
