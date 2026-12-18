// test_asio_header.cc
#include <cassert>
#include <iostream>

#include "lcy/asio/asio.hpp"

static void test_umbrella_header()
{
    std::cout << "[test_umbrella_header]\n";

    lcy::asio::io_context ioc;
    lcy::asio::ip::tcp::socket tcp_socket(ioc);
    lcy::asio::ip::udp::socket udp_socket(ioc);
    lcy::asio::local::stream::socket unix_stream(ioc);
    lcy::asio::local::datagram::socket unix_dgram(ioc);
    lcy::asio::steady_timer steady_timer(ioc);
    lcy::asio::system_timer system_timer(ioc);
    lcy::asio::signal_set signals(ioc, { SIGINT });
    lcy::asio::strand s(ioc);
    lcy::asio::work_guard guard(ioc);

    (void)tcp_socket;
    (void)udp_socket;
    (void)unix_stream;
    (void)unix_dgram;
    (void)steady_timer;
    (void)system_timer;
    (void)signals;
    (void)s;
    (void)guard;

    char data[4] = { 'a', 'b', 'c', 'd' };
    lcy::asio::mutable_buffer_view mv =
        lcy::asio::buffer_view(data, sizeof(data));
    assert(mv.size() == sizeof(data));
    lcy::asio::const_buffer_view cv = mv;
    assert(cv.size() == sizeof(data));
}

int main()
{
    test_umbrella_header();

    std::cout << "asio umbrella header tests passed\n";
    return 0;
}
