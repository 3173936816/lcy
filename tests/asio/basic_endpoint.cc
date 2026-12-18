// test_basic_endpoint.cc
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>

#include "lcy/asio/ip/tcp.hpp"
#include "lcy/asio/detail/throw_asio_exception.hpp"

using namespace lcy::asio;

static void test_default_endpoint()
{
    std::cout << "[test_default_endpoint]\n";

    ip::tcp::endpoint ep;
    assert(ep.is_v4());
    assert(ep.family() == AF_INET);
    assert(ep.size() == sizeof(sockaddr_in));
    assert(ep.to_string() == "0.0.0.0:0");

    ip::tcp::endpoint v4(ip::tcp::v4());
    assert(v4.is_v4());
    assert(v4.family() == AF_INET);
    assert(v4.protocol().family() == AF_INET);
    assert(v4.protocol().type() == SOCK_STREAM);
    assert(v4.protocol().protocol() == IPPROTO_TCP);
}

static void test_v4_from_string()
{
    std::cout << "[test_v4_from_string]\n";

    ip::tcp::endpoint ep("127.0.0.1", 8080);
    assert(ep.is_v4());
    assert(ep.family() == AF_INET);
    assert(ep.size() == sizeof(sockaddr_in));
    assert(ep.to_string() == "127.0.0.1:8080");
    assert(ep.protocol().family() == AF_INET);

    ip::tcp::endpoint same("127.0.0.1", 8080);
    ip::tcp::endpoint other_port("127.0.0.1", 8081);
    ip::tcp::endpoint other_ip("127.0.0.2", 8080);
    assert(ep == same);
    assert(!(ep == other_port));
    assert(!(ep == other_ip));
}

static void test_v6_from_string()
{
    std::cout << "[test_v6_from_string]\n";

    ip::tcp::endpoint ep("::1", 443);
    assert(!ep.is_v4());
    assert(ep.family() == AF_INET6);
    assert(ep.size() == sizeof(sockaddr_in6));
    assert(ep.protocol().family() == AF_INET6);
    assert(ep.protocol().type() == SOCK_STREAM);
    assert(ep.to_string() == "::1:443");

    ip::tcp::endpoint same("::1", 443);
    ip::tcp::endpoint other("::1", 444);
    assert(ep == same);
    assert(!(ep == other));
}

static void test_protocol_construction()
{
    std::cout << "[test_protocol_construction]\n";

    ip::tcp::endpoint ep(ip::tcp::v4(), 12345);
    assert(ep.is_v4());
    assert(ep.family() == AF_INET);
    assert(ep.to_string() == "0.0.0.0:12345");

    ip::tcp::endpoint ep6(ip::tcp::v6(), 12345);
    assert(!ep6.is_v4());
    assert(ep6.family() == AF_INET6);
    assert(ep6.protocol().family() == AF_INET6);
}

static void test_invalid_address()
{
    std::cout << "[test_invalid_address]\n";

    bool thrown = false;
    try {
        ip::tcp::endpoint ep("not-an-ip-address", 80);
        (void)ep;
    } catch ( const detail::asio_exception& e ) {
        thrown = true;
        std::string msg = e.what();
        assert(msg.find("basic_endpoint") != std::string::npos);
    }
    assert(thrown);
}

static void test_data_const_overload()
{
    std::cout << "[test_data_const_overload]\n";

    ip::tcp::endpoint ep("127.0.0.1", 8080);
    void* p = ep.data();
    assert(p != 0);

    const ip::tcp::endpoint& cep = ep;
    const void* cp = cep.data();
    assert(cp != 0);
    assert(std::memcmp(p, cp, ep.size()) == 0);

    sockaddr_in addr;
    std::memcpy(&addr, cp, sizeof(addr));
    assert(addr.sin_family == AF_INET);
    assert(ntohs(addr.sin_port) == 8080);
}

static void test_random_ports()
{
    std::cout << "[test_random_ports]\n";

    std::mt19937 rng(1234u);
    std::uniform_int_distribution<int> port_dist(1, 65535);

    for ( int i = 0; i < 200; ++i ) {
        int port = port_dist(rng);
        ip::tcp::endpoint ep("127.0.0.1", static_cast<std::uint16_t>(port));
        assert(ep.to_string() == "127.0.0.1:" + std::to_string(port));

        ip::tcp::endpoint copy("127.0.0.1", static_cast<std::uint16_t>(port));
        assert(ep == copy);
    }
}

int main()
{
    test_default_endpoint();
    test_v4_from_string();
    test_v6_from_string();
    test_protocol_construction();
    test_invalid_address();
    test_data_const_overload();
    test_random_ports();

    std::cout << "basic_endpoint tests passed\n";
    return 0;
}
