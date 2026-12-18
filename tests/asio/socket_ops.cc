// test_socket_ops.cc
#include <cassert>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <unistd.h>
#include <sys/ioctl.h>
#include <netinet/tcp.h>

#include "lcy/asio/ip/tcp.hpp"
#include "lcy/asio/ip/udp.hpp"
#include "lcy/asio/buffer_view.hpp"
#include "lcy/asio/detail/socket_ops.hpp"
#include "lcy/asio/error.hpp"

using namespace lcy::asio;
using namespace lcy::asio::detail;

namespace {

int open_tcp(lcy::system::error_code& ec)
{
    int fd = socket_ops::open(ip::tcp::v4(), ec);
    assert(fd >= 0);
    assert(!ec);
    return fd;
}

void connect_pair(int& client_fd, int& server_fd, ip::tcp::endpoint& server_ep)
{
    lcy::system::error_code ec;
    int listen_fd = open_tcp(ec);

    int one = 1;
    assert(socket_ops::setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR,
        &one, sizeof(one), ec) == 0);

    ip::tcp::endpoint bind_ep("127.0.0.1", 0);
    assert(socket_ops::bind(listen_fd, bind_ep, ec) == 0);
    assert(socket_ops::listen(listen_fd, 4, ec) == 0);
    assert(socket_ops::getsockname(listen_fd, server_ep, ec) == 0);
    assert(server_ep.to_string().find(":0") == std::string::npos);

    client_fd = open_tcp(ec);
    int res = socket_ops::connect(client_fd, server_ep, ec);
    if ( res != 0 ) {
        assert(ec == lcy::system::error::operation_in_progress);
        assert(socket_ops::poll_connect(client_fd, ec) == 0);
    }

    ip::tcp::endpoint peer;
    for ( ;; ) {
        int fd = socket_ops::accept(listen_fd, peer, ec);
        if ( fd >= 0 ) {
            server_fd = fd;
            break;
        }
        assert(ec == lcy::system::error::resource_unavailable_try_again
            || ec == lcy::system::error::operation_would_block);
        assert(socket_ops::poll_read(listen_fd, ec) == 0);
    }

    assert(socket_ops::close(listen_fd, ec) == 0);
}

void send_all(int fd, const std::string& data, std::mt19937& rng)
{
    std::uniform_int_distribution<std::size_t> step_dist(1, 64);
    std::size_t offset = 0;
    lcy::system::error_code ec;

    while ( offset < data.size() ) {
        std::size_t take = step_dist(rng);
        if ( take > data.size() - offset ) {
            take = data.size() - offset;
        }

        ssize_t n = socket_ops::send(fd,
            const_buffer_view(data.data() + offset, take), ec);
        if ( n < 0 ) {
            if ( ec == lcy::system::error::resource_unavailable_try_again
                    || ec == lcy::system::error::operation_would_block ) {
                assert(socket_ops::poll_write(fd, ec) == 0);
                continue;
            }
            assert(false);
        }
        assert(ec == lcy::system::error_code());
        offset += static_cast<std::size_t>(n);
    }
}

std::string recv_exact(int fd, std::size_t expected, std::mt19937& rng)
{
    std::uniform_int_distribution<std::size_t> buf_dist(1, 128);
    std::string out;
    out.reserve(expected);
    lcy::system::error_code ec;
    char buf[256];

    while ( out.size() < expected ) {
        assert(socket_ops::poll_read(fd, ec) == 0);
        std::size_t want = buf_dist(rng);
        if ( want > sizeof(buf) ) {
            want = sizeof(buf);
        }
        if ( want > expected - out.size() ) {
            want = expected - out.size();
        }

        ssize_t n = socket_ops::recv(fd,
            mutable_buffer_view(buf, want), ec);
        if ( n < 0 ) {
            if ( ec == lcy::system::error::resource_unavailable_try_again
                    || ec == lcy::system::error::operation_would_block ) {
                continue;
            }
            assert(false);
        }
        assert(n > 0);
        out.append(buf, static_cast<std::size_t>(n));
    }

    return out;
}

void test_open_close_and_is_stream()
{
    std::cout << "[test_open_close_and_is_stream]\n";

    lcy::system::error_code ec;
    int tcp_fd = open_tcp(ec);
    assert(socket_ops::is_stream_socket(tcp_fd, ec));
    assert(!ec);
    assert(socket_ops::close(tcp_fd, ec) == 0);
    assert(!ec);

    int udp_fd = socket_ops::open(ip::udp::v4(), ec);
    assert(udp_fd >= 0);
    assert(!socket_ops::is_stream_socket(udp_fd, ec));
    assert(!ec);
    assert(socket_ops::close(udp_fd, ec) == 0);

    bool stream = socket_ops::is_stream_socket(-1, ec);
    assert(!stream);
    assert(ec);
}

void test_tcp_roundtrip_random()
{
    std::cout << "[test_tcp_roundtrip_random]\n";

    for ( int round = 0; round < 20; ++round ) {
        std::mt19937 rng(1000u + round);
        int client_fd = -1;
        int server_fd = -1;
        ip::tcp::endpoint server_ep;
        connect_pair(client_fd, server_fd, server_ep);

        std::uniform_int_distribution<int> len_dist(1, 4000);
        std::uniform_int_distribution<int> byte_dist(0, 255);
        std::string payload;
        int len = len_dist(rng);
        payload.reserve(len);
        for ( int i = 0; i < len; ++i ) {
            payload.push_back(static_cast<char>(byte_dist(rng)));
        }

        send_all(client_fd, payload, rng);
        std::string got = recv_exact(server_fd, payload.size(), rng);
        assert(got == payload);

        lcy::system::error_code ec;
        ip::tcp::endpoint client_local;
        ip::tcp::endpoint server_peer;
        ip::tcp::endpoint server_local;
        ip::tcp::endpoint client_peer;
        assert(socket_ops::getsockname(client_fd, client_local, ec) == 0);
        assert(socket_ops::getpeername(server_fd, server_peer, ec) == 0);
        assert(socket_ops::getsockname(server_fd, server_local, ec) == 0);
        assert(socket_ops::getpeername(client_fd, client_peer, ec) == 0);
        assert(client_local == server_peer);
        assert(server_local == client_peer);

        int available_bytes = 0;
        assert(socket_ops::ioctl(client_fd, FIONREAD, ec,
            &available_bytes) == 0);
        assert(available_bytes == 0);

        assert(socket_ops::close(client_fd, ec) == 0);
        assert(socket_ops::poll_read(server_fd, ec) == 0);
        char eof_buf[8];
        ssize_t eof_read = socket_ops::recv(server_fd,
            mutable_buffer_view(eof_buf, sizeof(eof_buf)), ec);
        assert(eof_read == 0);
        assert(ec == make_asio_error_code(lcy::asio::error::eof));

        assert(socket_ops::close(server_fd, ec) == 0);
    }
}

void test_socket_options_raw()
{
    std::cout << "[test_socket_options_raw]\n";

    lcy::system::error_code ec;
    int fd = open_tcp(ec);

    int value = 1;
    assert(socket_ops::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY,
        &value, sizeof(value), ec) == 0);
    assert(!ec);

    int got = 0;
    socklen_t len = sizeof(got);
    assert(socket_ops::getsockopt(fd, IPPROTO_TCP, TCP_NODELAY,
        &got, &len, ec) == 0);
    assert(!ec);
    assert(got == 1);
    assert(len == sizeof(got));

    assert(socket_ops::close(fd, ec) == 0);

    assert(socket_ops::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY,
        &value, sizeof(value), ec) == -1);
    assert(ec == lcy::system::error::bad_file_descriptor);
}

void test_udp_roundtrip_random()
{
    std::cout << "[test_udp_roundtrip_random]\n";

    lcy::system::error_code ec;
    int server_fd = socket_ops::open(ip::udp::v4(), ec);
    assert(server_fd >= 0);

    ip::udp::endpoint bind_ep("127.0.0.1", 0);
    assert(socket_ops::bind(server_fd, bind_ep, ec) == 0);
    ip::udp::endpoint server_ep;
    assert(socket_ops::getsockname(server_fd, server_ep, ec) == 0);

    int client_fd = socket_ops::open(ip::udp::v4(), ec);
    assert(client_fd >= 0);
    assert(socket_ops::bind(client_fd,
        ip::udp::endpoint("127.0.0.1", 0), ec) == 0);
    ip::udp::endpoint client_ep;
    assert(socket_ops::getsockname(client_fd, client_ep, ec) == 0);

    std::mt19937 rng(5150u);
    std::uniform_int_distribution<int> len_dist(1, 1000);
    std::uniform_int_distribution<int> byte_dist(0, 255);

    for ( int round = 0; round < 50; ++round ) {
        int len = len_dist(rng);
        std::string payload;
        payload.reserve(len);
        for ( int i = 0; i < len; ++i ) {
            payload.push_back(static_cast<char>(byte_dist(rng)));
        }

        ssize_t sent = socket_ops::sendto(client_fd, server_ep,
            const_buffer_view(payload.data(), payload.size()), ec);
        assert(sent == static_cast<ssize_t>(payload.size()));
        assert(!ec);

        assert(socket_ops::poll_read(server_fd, ec) == 0);

        char buf[2048];
        ip::udp::endpoint from;
        ssize_t received = socket_ops::recvfrom(server_fd, from,
            mutable_buffer_view(buf, sizeof(buf)), ec);
        assert(received == static_cast<ssize_t>(payload.size()));
        assert(!ec);
        assert(std::string(buf, static_cast<std::size_t>(received)) == payload);
        assert(from == client_ep);
    }

    assert(socket_ops::close(client_fd, ec) == 0);
    assert(socket_ops::close(server_fd, ec) == 0);
}

void test_connect_refused()
{
    std::cout << "[test_connect_refused]\n";

    lcy::system::error_code ec;
    int listen_fd = open_tcp(ec);
    int one = 1;
    socket_ops::setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR,
        &one, sizeof(one), ec);
    ip::tcp::endpoint ep("127.0.0.1", 0);
    assert(socket_ops::bind(listen_fd, ep, ec) == 0);
    assert(socket_ops::getsockname(listen_fd, ep, ec) == 0);
    assert(socket_ops::close(listen_fd, ec) == 0);

    int fd = open_tcp(ec);
    int res = socket_ops::connect(fd, ep, ec);
    if ( res != 0 ) {
        if ( ec == lcy::system::error::operation_in_progress ) {
            assert(socket_ops::poll_connect(fd, ec) == -1);
        }
        assert(ec);
    }
    assert(socket_ops::close(fd, ec) == 0);
}

}   // namespace

int main()
{
    test_open_close_and_is_stream();
    test_tcp_roundtrip_random();
    test_socket_options_raw();
    test_udp_roundtrip_random();
    test_connect_refused();

    std::cout << "socket_ops tests passed\n";
    return 0;
}
