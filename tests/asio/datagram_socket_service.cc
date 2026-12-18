// test_datagram_socket_service.cc
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>

#include "lcy/asio/ip/udp.hpp"
#include "lcy/asio/buffer_view.hpp"
#include "lcy/asio/socket_option.hpp"
#include "lcy/asio/detail/scheduler.hpp"
#include "lcy/asio/detail/datagram_socket_service.hpp"

using namespace lcy::asio;
using namespace lcy::asio::detail;

static void test_sync_send_receive()
{
    std::cout << "[test_sync_send_receive]\n";

    lcy::system::error_code ec;
    scheduler sch(1);
    datagram_socket_service service(sch);
    datagram_socket_service::socket_impl server, client;

    service.construct(server);
    service.construct(client);

    assert(!service.is_open(server));
    service.open(server, ip::udp::v4(), ec);
    assert(!ec);

    ip::udp::endpoint bind_ep("127.0.0.1", 0);
    service.bind(server, bind_ep, ec);
    assert(!ec);

    ip::udp::endpoint server_ep;
    service.local_endpoint(server, server_ep, ec);
    assert(!ec);
    assert(server_ep.is_v4());

    service.open(client, ip::udp::v4(), ec);
    assert(!ec);
    service.bind(client,
        ip::udp::endpoint("127.0.0.1", 0), ec);
    assert(!ec);

    const char msg[] = "datagram-service";
    std::size_t sent = service.send_to(client, server_ep,
        const_buffer_view(msg, sizeof(msg) - 1), ec);
    assert(!ec);
    assert(sent == sizeof(msg) - 1);

    char buf[64] = { 0 };
    ip::udp::endpoint from;
    std::size_t received = service.receive_from(server, from,
        mutable_buffer_view(buf, sizeof(buf)), ec);
    assert(!ec);
    assert(received == sizeof(msg) - 1);
    assert(std::string(buf, received) == std::string(msg, sizeof(msg) - 1));
    assert(from.is_v4());

    service.close(client, ec);
    assert(!ec);
    service.close(server, ec);
    assert(!ec);
}

static void test_async_receive_from()
{
    std::cout << "[test_async_receive_from]\n";

    lcy::system::error_code ec;
    scheduler sch(1);
    datagram_socket_service service(sch);
    datagram_socket_service::socket_impl server, client;

    service.construct(server);
    service.construct(client);

    service.open(server, ip::udp::v4(), ec);
    assert(!ec);
    service.bind(server, ip::udp::endpoint("127.0.0.1", 0), ec);
    assert(!ec);

    ip::udp::endpoint server_ep;
    service.local_endpoint(server, server_ep, ec);
    assert(!ec);

    service.open(client, ip::udp::v4(), ec);
    assert(!ec);

    char buf[64] = { 0 };
    ip::udp::endpoint from;
    bool received = false;
    lcy::system::error_code recv_ec;

    service.async_receive_from(server, from,
        mutable_buffer_view(buf, sizeof(buf)),
        [&](lcy::system::error_code e, std::size_t n) {
            recv_ec = e;
            assert(n == 5);
            received = true;
        });

    service.send_to(client, server_ep,
        const_buffer_view("hello", 5), ec);
    assert(!ec);

    sch.run();
    assert(received);
    assert(!recv_ec);
    assert(std::string(buf, 5) == "hello");

    service.close(client, ec);
    service.close(server, ec);
}

static void test_error_paths()
{
    std::cout << "[test_error_paths]\n";

    lcy::system::error_code ec;
    scheduler sch(1);
    datagram_socket_service service(sch);
    datagram_socket_service::socket_impl s;
    service.construct(s);

    char buf[8];
    ip::udp::endpoint from;
    std::size_t n = service.receive_from(s, from,
        mutable_buffer_view(buf, sizeof(buf)), ec);
    assert(ec == lcy::system::error::bad_file_descriptor);
    assert(n == 0);

    n = service.send_to(s, ip::udp::endpoint("127.0.0.1", 9),
        const_buffer_view("x", 1), ec);
    assert(ec == lcy::system::error::bad_file_descriptor);
    assert(n == 0);

    service.open(s, ip::udp::v4(), ec);
    assert(!ec);
    service.open(s, ip::udp::v4(), ec);
    assert(ec == lcy::asio::error::already_open);

    socket_option::reuse_address opt(1);
    service.set_option(s, opt, ec);
    assert(!ec);
    socket_option::reuse_address got;
    service.get_option(s, got, ec);
    assert(!ec);

    service.close(s, ec);
    assert(!ec);
    service.close(s, ec);
    assert(ec == lcy::system::error::bad_file_descriptor);
}

int main()
{
    test_sync_send_receive();
    test_async_receive_from();
    test_error_paths();

    std::cout << "datagram_socket_service tests passed\n";
    return 0;
}
