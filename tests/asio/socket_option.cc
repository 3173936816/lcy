// test_socket_option.cc
#include <cassert>
#include <cstddef>
#include <cstring>
#include <iostream>
#include <random>
#include <sys/socket.h>

#include "lcy/asio/socket_option.hpp"
#include "lcy/asio/io_context.hpp"
#include "lcy/asio/ip/tcp.hpp"

using namespace lcy::asio;

static void test_basic_option()
{
    std::cout << "[test_basic_option]\n";

    socket_option::tcp_nodelay opt;
    assert(opt.level() == IPPROTO_TCP);
    assert(opt.name() == TCP_NODELAY);
    assert(opt.data_len() == sizeof(int));
    assert(opt.value() == 0);
    assert(opt.data() != 0);

    socket_option::tcp_nodelay set(1);
    assert(set.value() == 1);

    void* mut = set.data();
    int* intp = static_cast<int*>(mut);
    assert(*intp == 1);
    *intp = 0;
    assert(set.value() == 0);

    const socket_option::tcp_nodelay& copt = set;
    const void* cp = copt.data();
    assert(cp != 0);
    assert(std::memcmp(cp, &set.value(), sizeof(int)) == 0);

    socket_option::tcp_nodelay assigned;
    assigned = socket_option::tcp_nodelay(1);
    assert(assigned.value() == 1);
}

static void test_option_levels_and_names()
{
    std::cout << "[test_option_levels_and_names]\n";

    socket_option::reuse_address reuse_addr;
    assert(reuse_addr.level() == SOL_SOCKET);
    assert(reuse_addr.name() == SO_REUSEADDR);

    socket_option::reuse_port reuse_port;
    assert(reuse_port.level() == SOL_SOCKET);
    assert(reuse_port.name() == SO_REUSEPORT);

    socket_option::keep_alive keep_alive;
    assert(keep_alive.level() == SOL_SOCKET);
    assert(keep_alive.name() == SO_KEEPALIVE);

    socket_option::broadcast broadcast;
    assert(broadcast.level() == SOL_SOCKET);
    assert(broadcast.name() == SO_BROADCAST);

    socket_option::receive_buffer_size rcvbuf;
    assert(rcvbuf.level() == SOL_SOCKET);
    assert(rcvbuf.name() == SO_RCVBUF);

    socket_option::send_buffer_size sndbuf;
    assert(sndbuf.level() == SOL_SOCKET);
    assert(sndbuf.name() == SO_SNDBUF);

    socket_option::error err;
    assert(err.level() == SOL_SOCKET);
    assert(err.name() == SO_ERROR);
}

static void test_real_socket_options()
{
    std::cout << "[test_real_socket_options]\n";

    io_context ioc;
    ip::tcp::socket socket(ioc);
    lcy::system::error_code ec;

    socket.open(ip::tcp::v4(), ec);
    assert(!ec);

    socket.set_option(socket_option::tcp_nodelay(1), ec);
    assert(!ec);

    socket_option::tcp_nodelay got;
    const ip::tcp::socket& csocket = socket;
    csocket.get_option(got, ec);
    assert(!ec);
    assert(got.value() == 1);

    socket.set_option(socket_option::tcp_nodelay(0));
    csocket.get_option(got);
    assert(got.value() == 0);

    socket_option::keep_alive ka(1);
    socket.set_option(ka, ec);
    assert(!ec);

    socket_option::keep_alive ka_got;
    csocket.get_option(ka_got, ec);
    assert(!ec);
    assert(ka_got.value() != 0);

    socket.close(ec);
    assert(!ec);
}

static void test_random_toggle()
{
    std::cout << "[test_random_toggle]\n";

    io_context ioc;
    ip::tcp::socket socket(ioc);
    lcy::system::error_code ec;
    socket.open(ip::tcp::v4(), ec);
    assert(!ec);

    std::mt19937 rng(99u);
    std::uniform_int_distribution<int> dist(0, 1);

    for ( int i = 0; i < 100; ++i ) {
        int value = dist(rng);
        socket.set_option(socket_option::tcp_nodelay(value), ec);
        assert(!ec);

        socket_option::tcp_nodelay got;
        socket.get_option(got, ec);
        assert(!ec);
        assert(got.value() == value);
    }

    socket.close(ec);
}

int main()
{
    test_basic_option();
    test_option_levels_and_names();
    test_real_socket_options();
    test_random_toggle();

    std::cout << "socket_option tests passed\n";
    return 0;
}
