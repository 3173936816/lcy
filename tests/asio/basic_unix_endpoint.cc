// test_basic_unix_endpoint.cc
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>

#include "lcy/asio/local/stream.hpp"
#include "lcy/asio/local/datagram.hpp"
#include "lcy/asio/detail/throw_asio_exception.hpp"

using namespace lcy::asio;

static void test_default_endpoint()
{
    std::cout << "[test_default_endpoint]\n";

    local::stream::endpoint ep;
    assert(ep.family() == AF_UNIX);
    assert(ep.size() == sizeof(sockaddr_un));
    assert(ep.to_string().empty());
    assert(ep.protocol().family() == AF_UNIX);
    assert(ep.protocol().type() == SOCK_STREAM);
    assert(ep.protocol().protocol() == 0);

    local::stream::endpoint same;
    assert(ep == same);
}

static void test_path_endpoint()
{
    std::cout << "[test_path_endpoint]\n";

    const std::string path = "/tmp/lcy_unix_endpoint_test.sock";
    local::stream::endpoint ep(path);
    assert(ep.family() == AF_UNIX);
    assert(ep.size() == sizeof(sockaddr_un));
    assert(ep.to_string() == path);
    assert(ep.protocol().type() == SOCK_STREAM);

    local::stream::endpoint same(path);
    local::stream::endpoint other("/tmp/lcy_unix_endpoint_other.sock");
    assert(ep == same);
    assert(!(ep == other));

    local::datagram::endpoint dgram(path);
    assert(dgram.family() == AF_UNIX);
    assert(dgram.protocol().type() == SOCK_DGRAM);
    assert(dgram.to_string() == path);
}

static void test_data_const_overload()
{
    std::cout << "[test_data_const_overload]\n";

    const std::string path = "/tmp/lcy_unix_endpoint_data.sock";
    local::stream::endpoint ep(path);
    void* p = ep.data();
    assert(p != 0);

    const local::stream::endpoint& cep = ep;
    const void* cp = cep.data();
    assert(cp != 0);
    assert(std::memcmp(p, cp, sizeof(sockaddr_un)) == 0);

    sockaddr_un addr;
    std::memcpy(&addr, cp, sizeof(addr));
    assert(addr.sun_family == AF_UNIX);
    assert(std::string(addr.sun_path) == path);
}

static void test_path_too_long()
{
    std::cout << "[test_path_too_long]\n";

    bool thrown = false;
    try {
        std::string too_long(sizeof(((struct sockaddr_un*)0)->sun_path) + 1, 'a');
        local::stream::endpoint ep(too_long);
        (void)ep;
    } catch ( const detail::asio_exception& e ) {
        thrown = true;
        std::string msg = e.what();
        assert(msg.find("unix_endpoint") != std::string::npos);
    }
    assert(thrown);
}

int main()
{
    test_default_endpoint();
    test_path_endpoint();
    test_data_const_overload();
    test_path_too_long();

    std::cout << "basic_unix_endpoint tests passed\n";
    return 0;
}
