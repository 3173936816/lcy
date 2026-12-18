// test_local_datagram.cc
#include <cassert>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <unistd.h>

#include "lcy/asio/io_context.hpp"
#include "lcy/asio/local/datagram.hpp"
#include "lcy/asio/buffer_view.hpp"

using namespace lcy::asio;

static std::string make_path(const std::string& tag)
{
    return "/tmp/lcy_local_dgram_" + tag + "_"
        + std::to_string(static_cast<long long>(::getpid())) + ".sock";
}

static void test_sync_send_receive_random()
{
    std::cout << "[test_sync_send_receive_random]\n";

    const std::string server_path = make_path("server");
    const std::string client_path = make_path("client");
    ::unlink(server_path.c_str());
    ::unlink(client_path.c_str());

    io_context ioc;
    lcy::system::error_code ec;

    local::datagram::socket server(ioc);
    server.open(local::datagram(), ec);
    assert(!ec);
    server.bind(local::datagram::endpoint(server_path), ec);
    assert(!ec);

    local::datagram::socket client(ioc);
    client.open(local::datagram(), ec);
    assert(!ec);
    client.bind(local::datagram::endpoint(client_path), ec);
    assert(!ec);

    std::mt19937 rng(456u);
    std::uniform_int_distribution<int> len_dist(1, 1000);
    std::uniform_int_distribution<int> byte_dist(0, 255);

    for ( int round = 0; round < 30; ++round ) {
        int len = len_dist(rng);
        std::string payload;
        payload.reserve(len);
        for ( int i = 0; i < len; ++i ) {
            payload.push_back(static_cast<char>(byte_dist(rng)));
        }

        std::size_t sent = client.send_to(
            local::datagram::endpoint(server_path),
            const_buffer_view(payload.data(), payload.size()), ec);
        assert(!ec);
        assert(sent == payload.size());

        char buf[2048];
        local::datagram::endpoint from;
        std::size_t received = server.receive_from(
            from, mutable_buffer_view(buf, sizeof(buf)), ec);
        assert(!ec);
        assert(received == payload.size());
        assert(std::string(buf, received) == payload);
        assert(from.to_string() == client_path);
    }

    client.close();
    server.close();
    ::unlink(server_path.c_str());
    ::unlink(client_path.c_str());
}

static void test_async_receive_from()
{
    std::cout << "[test_async_receive_from]\n";

    const std::string server_path = make_path("async_server");
    const std::string client_path = make_path("async_client");
    ::unlink(server_path.c_str());
    ::unlink(client_path.c_str());

    io_context ioc(1);
    lcy::system::error_code ec;

    local::datagram::socket server(ioc);
    server.open(local::datagram(), ec);
    assert(!ec);
    server.bind(local::datagram::endpoint(server_path), ec);
    assert(!ec);

    local::datagram::socket client(ioc);
    client.open(local::datagram(), ec);
    assert(!ec);
    client.bind(local::datagram::endpoint(client_path), ec);
    assert(!ec);

    const std::string payload = "unix dgram async";
    char buf[64] = { 0 };
    local::datagram::endpoint from;
    bool received = false;
    lcy::system::error_code recv_ec;

    server.async_receive_from(from, mutable_buffer_view(buf, sizeof(buf)),
        [&](lcy::system::error_code e, std::size_t n) {
            recv_ec = e;
            assert(n == payload.size());
            received = true;
            ioc.stop();
        });

    std::size_t sent = client.send_to(
        local::datagram::endpoint(server_path),
        const_buffer_view(payload.data(), payload.size()), ec);
    assert(!ec);
    assert(sent == payload.size());

    ioc.run();
    assert(received);
    assert(!recv_ec);
    assert(std::string(buf, payload.size()) == payload);
    assert(from.to_string() == client_path);

    client.close();
    server.close();
    ::unlink(server_path.c_str());
    ::unlink(client_path.c_str());
}

static void test_not_open_errors()
{
    std::cout << "[test_not_open_errors]\n";

    io_context ioc;
    lcy::system::error_code ec;
    local::datagram::socket socket(ioc);

    char buf[8];
    local::datagram::endpoint from;
    std::size_t received = socket.receive_from(
        from, mutable_buffer_view(buf, sizeof(buf)), ec);
    assert(ec == lcy::system::error::bad_file_descriptor);
    assert(received == 0);

    std::size_t sent = socket.send_to(
        local::datagram::endpoint("/tmp/lcy_nonexistent_dgram"),
        const_buffer_view("abc", 3), ec);
    assert(ec == lcy::system::error::bad_file_descriptor);
    assert(sent == 0);
}

int main()
{
    test_sync_send_receive_random();
    test_async_receive_from();
    test_not_open_errors();

    std::cout << "local datagram socket tests passed\n";
    return 0;
}
