// test_basic_socket.cc
#include <cassert>
#include <chrono>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <thread>

#include "lcy/asio/io_context.hpp"
#include "lcy/asio/ip/tcp.hpp"
#include "lcy/asio/socket_option.hpp"
#include "lcy/asio/buffer_view.hpp"
#include "lcy/asio/detail/throw_asio_exception.hpp"
#include "lcy/asio/error.hpp"

using namespace lcy::asio;

static void test_sync_connect_and_const_getters()
{
    std::cout << "[test_sync_connect_and_const_getters]\n";

    io_context ioc;
    lcy::system::error_code ec;

    ip::tcp::acceptor acceptor(ioc);
    acceptor.open(ip::tcp::v4(), ec);
    assert(!ec);
    acceptor.set_option(socket_option::reuse_address(1), ec);
    assert(!ec);
    acceptor.bind(ip::tcp::endpoint("127.0.0.1", 0), ec);
    assert(!ec);
    acceptor.listen(4, ec);
    assert(!ec);

    ip::tcp::endpoint listen_ep;
    acceptor.local_endpoint(listen_ep, ec);
    assert(!ec);
    assert(listen_ep.is_v4());
    assert(listen_ep.to_string().find(":0") == std::string::npos);

    ip::tcp::socket client(ioc);
    client.open(ip::tcp::v4(), ec);
    assert(!ec);
    assert(client.is_open());
    client.connect(listen_ep, ec);
    assert(!ec);

    ip::tcp::socket server(ioc);
    ip::tcp::endpoint peer;
    acceptor.accept(server, peer, ec);
    assert(!ec);
    assert(server.is_open());
    assert(peer.is_v4());

    const ip::tcp::socket& cclient = client;
    const ip::tcp::socket& cserver = server;

    assert(cclient.is_open());
    assert(cserver.is_open());
    assert(cclient.native_handle() >= 0);
    assert(cserver.native_handle() >= 0);
    assert(&cclient.get_executor() == &ioc);
    assert(&cserver.get_executor() == &ioc);

    ip::tcp::endpoint client_local;
    ip::tcp::endpoint client_remote;
    cclient.local_endpoint(client_local, ec);
    assert(!ec);
    cclient.remote_endpoint(client_remote, ec);
    assert(!ec);
    assert(client_remote == listen_ep);
    assert(!(client_local == listen_ep));

    ip::tcp::endpoint server_local;
    ip::tcp::endpoint server_remote;
    cserver.local_endpoint(server_local, ec);
    assert(!ec);
    cserver.remote_endpoint(server_remote, ec);
    assert(!ec);
    assert(server_local == listen_ep);
    assert(server_remote == client_local);

    // Throwing overloads of read-only getters.
    ip::tcp::endpoint ep_thrown;
    cclient.local_endpoint(ep_thrown);
    assert(ep_thrown == client_local);
    cclient.remote_endpoint(ep_thrown);
    assert(ep_thrown == listen_ep);

    socket_option::tcp_nodelay opt;
    cclient.get_option(opt, ec);
    assert(!ec);
    client.set_option(socket_option::tcp_nodelay(1), ec);
    assert(!ec);
    cclient.get_option(opt);
    assert(opt.value() == 1);

    std::size_t avail = cserver.available(ec);
    assert(!ec);
    assert(avail == 0);
    assert(cserver.available() == 0);

    client.close(ec);
    server.close(ec);
    acceptor.close(ec);
}

static void test_random_data_exchange()
{
    std::cout << "[test_random_data_exchange]\n";

    io_context ioc;
    lcy::system::error_code ec;
    ip::tcp::acceptor acceptor(ioc, ip::tcp::endpoint("127.0.0.1", 0));

    ip::tcp::endpoint listen_ep;
    acceptor.local_endpoint(listen_ep, ec);
    assert(!ec);

    ip::tcp::socket client(ioc);
    client.open(ip::tcp::v4(), ec);
    assert(!ec);
    client.connect(listen_ep, ec);
    assert(!ec);

    ip::tcp::socket server(ioc);
    ip::tcp::endpoint peer;
    acceptor.accept(server, peer, ec);
    assert(!ec);

    std::mt19937 rng(2026u);
    std::uniform_int_distribution<int> len_dist(1, 1000);
    std::uniform_int_distribution<int> byte_dist(0, 255);

    for ( int round = 0; round < 20; ++round ) {
        int len = len_dist(rng);
        std::string payload;
        payload.reserve(len);
        for ( int i = 0; i < len; ++i ) {
            payload.push_back(static_cast<char>(byte_dist(rng)));
        }

        // Wait for availability to become observable.
        std::size_t sent_total = 0;
        while ( sent_total < payload.size() ) {
            std::size_t take = payload.size() - sent_total;
            if ( take > 64 ) {
                take = 64;
            }
            std::size_t sent = client.send(buffer_view(
                payload.data() + sent_total, take), ec);
            assert(!ec);
            assert(sent > 0);
            sent_total += sent;
        }

        for ( int spin = 0; spin < 200; ++spin ) {
            const ip::tcp::socket& cserver = server;
            if ( cserver.available(ec) >= payload.size() ) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        const ip::tcp::socket& cserver = server;
        std::size_t available = cserver.available(ec);
        assert(!ec);
        assert(available == payload.size());

        std::string received;
        received.reserve(payload.size());
        char buf[256];
        while ( received.size() < payload.size() ) {
            std::size_t want = payload.size() - received.size();
            if ( want > sizeof(buf) ) {
                want = sizeof(buf);
            }
            std::size_t n = server.receive(
                buffer_view(buf, want), ec);
            assert(!ec);
            assert(n > 0);
            received.append(buf, n);
        }
        assert(received == payload);
    }

    client.close();
    server.close();
    acceptor.close();
}

static void test_error_overloads()
{
    std::cout << "[test_error_overloads]\n";

    io_context ioc;
    lcy::system::error_code ec;
    ip::tcp::socket socket(ioc);

    socket_option::tcp_nodelay opt;
    socket.get_option(opt, ec);
    assert(ec == lcy::system::error::bad_file_descriptor);

    ip::tcp::endpoint ep;
    socket.local_endpoint(ep, ec);
    assert(ec == lcy::system::error::bad_file_descriptor);
    socket.remote_endpoint(ep, ec);
    assert(ec == lcy::system::error::bad_file_descriptor);

    socket.available(ec);
    assert(ec == lcy::system::error::bad_file_descriptor);

    socket.open(ip::tcp::v4(), ec);
    assert(!ec);
    socket.open(ip::tcp::v4(), ec);
    assert(ec == lcy::asio::error::already_open);

    bool thrown = false;
    try {
        socket.open(ip::tcp::v4());
    } catch ( const detail::asio_exception& ) {
        thrown = true;
    }
    assert(thrown);

    ip::tcp::socket closed(ioc);
    thrown = false;
    try {
        closed.get_option(opt);
    } catch ( const detail::asio_exception& ) {
        thrown = true;
    }
    assert(thrown);

    thrown = false;
    try {
        closed.local_endpoint(ep);
    } catch ( const detail::asio_exception& ) {
        thrown = true;
    }
    assert(thrown);

    thrown = false;
    try {
        closed.remote_endpoint(ep);
    } catch ( const detail::asio_exception& ) {
        thrown = true;
    }
    assert(thrown);
}

static void test_eof_receive()
{
    std::cout << "[test_eof_receive]\n";

    io_context ioc;
    lcy::system::error_code ec;
    ip::tcp::acceptor acceptor(ioc, ip::tcp::endpoint("127.0.0.1", 0));

    ip::tcp::endpoint listen_ep;
    acceptor.local_endpoint(listen_ep, ec);

    ip::tcp::socket client(ioc);
    client.open(ip::tcp::v4(), ec);
    client.connect(listen_ep, ec);

    ip::tcp::socket server(ioc);
    ip::tcp::endpoint peer;
    acceptor.accept(server, peer, ec);

    client.close(ec);

    char buf[16];
    std::size_t n = server.receive(buffer_view(buf, sizeof(buf)), ec);
    assert(n == 0);
    assert(ec == detail::make_asio_error_code(
        lcy::asio::error::eof));

    server.close();
    acceptor.close();
}

int main()
{
    test_sync_connect_and_const_getters();
    test_random_data_exchange();
    test_error_overloads();
    test_eof_receive();

    std::cout << "basic_socket tests passed\n";
    return 0;
}
