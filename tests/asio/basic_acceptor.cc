// test_basic_acceptor.cc
#include <cassert>
#include <iostream>
#include <string>

#include "lcy/asio/io_context.hpp"
#include "lcy/asio/ip/tcp.hpp"
#include "lcy/asio/socket_option.hpp"
#include "lcy/asio/detail/throw_asio_exception.hpp"

using namespace lcy::asio;

static void test_construct_with_options()
{
    std::cout << "[test_construct_with_options]\n";

    io_context ioc;
    ip::tcp::acceptor acceptor(ioc,
        ip::tcp::endpoint("127.0.0.1", 0),
        socket_option::reuse_address(1));

    assert(acceptor.is_open());
    assert(acceptor.native_handle() >= 0);
    assert(&acceptor.get_executor() == &ioc);

    const ip::tcp::acceptor& cacc = acceptor;
    ip::tcp::endpoint ep;
    cacc.local_endpoint(ep);
    assert(ep.is_v4());
    assert(ep.to_string().find(":0") == std::string::npos);
    cacc.local_endpoint(ep);

    socket_option::reuse_address opt;
    cacc.get_option(opt);
    assert(opt.value() != 0);

    lcy::system::error_code ec;
    cacc.get_option(opt, ec);
    assert(!ec);
    assert(opt.value() != 0);

    int fd = cacc.native_handle();
    assert(fd >= 0);
}

static void test_sync_accept()
{
    std::cout << "[test_sync_accept]\n";

    io_context ioc;
    lcy::system::error_code ec;
    ip::tcp::acceptor acceptor(ioc, ip::tcp::endpoint("127.0.0.1", 0));

    ip::tcp::endpoint listen_ep;
    acceptor.local_endpoint(listen_ep, ec);
    assert(!ec);

    ip::tcp::socket client(ioc);
    client.open(ip::tcp::v4(), ec);
    client.connect(listen_ep, ec);
    assert(!ec);

    ip::tcp::socket server(ioc);
    ip::tcp::endpoint remote;
    acceptor.accept(server, remote, ec);
    assert(!ec);
    assert(server.is_open());
    assert(remote.is_v4());

    acceptor.close(ec);
    assert(!ec);
    assert(!acceptor.is_open());
}

static void test_async_accept()
{
    std::cout << "[test_async_accept]\n";

    io_context ioc(1);
    lcy::system::error_code ec;
    ip::tcp::acceptor acceptor(ioc, ip::tcp::endpoint("127.0.0.1", 0));

    ip::tcp::endpoint listen_ep;
    acceptor.local_endpoint(listen_ep, ec);

    ip::tcp::socket client(ioc);
    client.open(ip::tcp::v4(), ec);
    client.connect(listen_ep, ec);
    assert(!ec);

    ip::tcp::socket server(ioc);
    ip::tcp::endpoint remote;
    bool accepted = false;
    lcy::system::error_code accept_ec;

    acceptor.async_accept(server, remote,
        [&](lcy::system::error_code ec) {
            accept_ec = ec;
            accepted = true;
            ioc.stop();
        });

    ioc.run();
    assert(accepted);
    assert(!accept_ec);
    assert(server.is_open());

    acceptor.close(ec);
    client.close(ec);
    server.close(ec);
}

static void test_error_paths()
{
    std::cout << "[test_error_paths]\n";

    io_context ioc;
    lcy::system::error_code ec;

    ip::tcp::acceptor acceptor(ioc);
    assert(!acceptor.is_open());

    acceptor.close(ec);
    assert(ec == lcy::system::error::bad_file_descriptor);

    acceptor.open(ip::tcp::v4(), ec);
    assert(!ec);
    acceptor.open(ip::tcp::v4(), ec);
    assert(ec == lcy::asio::error::already_open);

    acceptor.bind(ip::tcp::endpoint("127.0.0.1", 0), ec);
    assert(!ec);
    acceptor.listen(4, ec);
    assert(!ec);

    bool thrown = false;
    try {
        acceptor.open(ip::tcp::v4());
    } catch ( const detail::asio_exception& ) {
        thrown = true;
    }
    assert(thrown);

    acceptor.close();
    assert(!acceptor.is_open());

    thrown = false;
    try {
        socket_option::reuse_address opt;
        acceptor.get_option(opt);
    } catch ( const detail::asio_exception& ) {
        thrown = true;
    }
    assert(thrown);

    thrown = false;
    try {
        ip::tcp::endpoint ep;
        acceptor.local_endpoint(ep);
    } catch ( const detail::asio_exception& ) {
        thrown = true;
    }
    assert(thrown);

    acceptor.cancel();
}

static void test_close_and_reopen()
{
    std::cout << "[test_close_and_reopen]\n";

    io_context ioc;
    lcy::system::error_code ec;
    ip::tcp::acceptor acceptor(ioc);

    acceptor.open(ip::tcp::v4(), ec);
    assert(!ec);
    acceptor.bind(ip::tcp::endpoint("127.0.0.1", 0), ec);
    assert(!ec);
    acceptor.listen(1, ec);
    assert(!ec);

    ip::tcp::endpoint ep;
    acceptor.local_endpoint(ep, ec);
    assert(!ec);

    acceptor.close(ec);
    assert(!ec);
    assert(!acceptor.is_open());

    acceptor.open(ip::tcp::v4(), ec);
    assert(!ec);
    assert(acceptor.is_open());
    acceptor.close();
}

int main()
{
    test_construct_with_options();
    test_sync_accept();
    test_async_accept();
    test_error_paths();
    test_close_and_reopen();

    std::cout << "basic_acceptor tests passed\n";
    return 0;
}
