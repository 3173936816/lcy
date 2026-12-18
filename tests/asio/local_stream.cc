// test_local_stream.cc
#include <cassert>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <unistd.h>

#include "lcy/asio/io_context.hpp"
#include "lcy/asio/local/stream.hpp"
#include "lcy/asio/buffer_view.hpp"
#include "lcy/asio/stream_read.hpp"
#include "lcy/asio/stream_write.hpp"
#include "lcy/asio/detail/throw_asio_exception.hpp"

using namespace lcy::asio;

static std::string make_path(const std::string& tag)
{
    return "/tmp/lcy_local_stream_" + tag + "_"
        + std::to_string(static_cast<long long>(::getpid())) + ".sock";
}

static void test_sync_echo_random()
{
    std::cout << "[test_sync_echo_random]\n";

    const std::string path = make_path("sync");
    const std::string client_path = make_path("sync_client");
    ::unlink(path.c_str());
    ::unlink(client_path.c_str());

    io_context ioc;
    lcy::system::error_code ec;
    local::stream::endpoint ep(path);

    local::stream::acceptor acceptor(ioc, ep);
    assert(acceptor.is_open());

    const local::stream::acceptor& cacc = acceptor;
    local::stream::endpoint local_ep;
    cacc.local_endpoint(local_ep);
    assert(local_ep.to_string() == path);
    assert(cacc.native_handle() >= 0);
    assert(&cacc.get_executor() == &ioc);

    local::stream::socket client(ioc);
    client.open(local::stream(), ec);
    assert(!ec);
    client.bind(local::stream::endpoint(client_path), ec);
    assert(!ec);
    client.connect(ep, ec);
    assert(!ec);

    local::stream::socket server(ioc);
    local::stream::endpoint remote;
    acceptor.accept(server, remote, ec);
    assert(!ec);
    assert(remote.to_string() == client_path);

    std::mt19937 rng(123u);
    std::uniform_int_distribution<int> len_dist(1, 1000);
    std::uniform_int_distribution<int> byte_dist(0, 255);

    for ( int round = 0; round < 20; ++round ) {
        int len = len_dist(rng);
        std::string payload;
        payload.reserve(len);
        for ( int i = 0; i < len; ++i ) {
            payload.push_back(static_cast<char>(byte_dist(rng)));
        }

        std::size_t written = write(client,
            const_buffer_view(payload.data(), payload.size()), ec);
        assert(!ec);
        assert(written == payload.size());

        std::string received(payload.size(), '\0');
        std::size_t read_bytes = read(server,
            mutable_buffer_view(&received[0], received.size()), ec);
        assert(!ec);
        assert(read_bytes == payload.size());
        assert(received == payload);
    }

    client.close();
    server.close();
    acceptor.close();
    ::unlink(path.c_str());
    ::unlink(client_path.c_str());
}

static void test_async_accept()
{
    std::cout << "[test_async_accept]\n";

    const std::string path = make_path("accept");
    const std::string client_path = make_path("accept_client");
    ::unlink(path.c_str());
    ::unlink(client_path.c_str());

    io_context ioc(1);
    lcy::system::error_code ec;
    local::stream::endpoint ep(path);

    local::stream::acceptor acceptor(ioc, ep);
    local::stream::socket server(ioc);
    local::stream::endpoint remote;
    bool accepted = false;
    lcy::system::error_code accept_ec;

    acceptor.async_accept(server, remote,
        [&](lcy::system::error_code e) {
            accept_ec = e;
            accepted = true;
        });

    local::stream::socket client(ioc);
    client.open(local::stream(), ec);
    assert(!ec);
    client.bind(local::stream::endpoint(client_path), ec);
    assert(!ec);
    client.connect(ep, ec);
    assert(!ec);

    ioc.run();
    assert(accepted);
    assert(!accept_ec);
    assert(server.is_open());
    assert(remote.to_string() == client_path);

    client.close();
    server.close();
    acceptor.close();
    ::unlink(path.c_str());
    ::unlink(client_path.c_str());
}

static void test_async_transfer()
{
    std::cout << "[test_async_transfer]\n";

    const std::string path = make_path("transfer");
    ::unlink(path.c_str());

    io_context ioc(1);
    lcy::system::error_code ec;
    local::stream::endpoint ep(path);

    local::stream::acceptor acceptor(ioc, ep);
    local::stream::socket client(ioc);
    client.open(local::stream(), ec);
    assert(!ec);
    client.connect(ep, ec);
    assert(!ec);

    local::stream::socket server(ioc);
    local::stream::endpoint remote;
    acceptor.accept(server, remote, ec);
    assert(!ec);

    const std::string payload = "async unix stream";
    char read_buf[64] = { 0 };
    bool read_done = false;
    lcy::system::error_code read_ec;
    async_read(server, mutable_buffer_view(read_buf, payload.size()),
        [&](lcy::system::error_code e, std::size_t n) {
            read_ec = e;
            assert(n == payload.size());
            read_done = true;
            ioc.stop();
        });
    write(client, const_buffer_view(payload.data(), payload.size()), ec);
    assert(!ec);

    ioc.run();
    assert(read_done);
    assert(!read_ec);
    assert(std::string(read_buf, payload.size()) == payload);

    client.close();
    server.close();
    acceptor.close();
    ::unlink(path.c_str());
}

static void test_connect_failure()
{
    std::cout << "[test_connect_failure]\n";

    const std::string path = make_path("missing");
    ::unlink(path.c_str());

    io_context ioc;
    lcy::system::error_code ec;
    local::stream::socket client(ioc);
    client.open(local::stream(), ec);
    assert(!ec);
    client.connect(local::stream::endpoint(path), ec);
    assert(ec);
    client.close();

    bool thrown = false;
    try {
        local::stream::socket bad(ioc);
        bad.open(local::stream());
        bad.connect(local::stream::endpoint(path));
    } catch ( const detail::asio_exception& ) {
        thrown = true;
    }
    assert(thrown);
}

int main()
{
    test_sync_echo_random();
    test_async_accept();
    test_async_transfer();
    test_connect_failure();

    std::cout << "local stream socket tests passed\n";
    return 0;
}
