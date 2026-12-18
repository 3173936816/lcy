// test_throw_asio_exception.cc
#include <cassert>
#include <cstring>
#include <exception>
#include <iostream>
#include <string>

#include "lcy/asio/detail/throw_asio_exception.hpp"

using namespace lcy::asio;

static void test_throw_asio_error()
{
    std::cout << "[test_throw_asio_error]\n";

    bool caught = false;
    try {
        lcy::system::error_code ec =
            detail::make_asio_error_code(error::eof);
        detail::throw_asio_exception(ec, "lcy::test_function");
    } catch ( const detail::asio_exception& e ) {
        caught = true;
        std::string msg = e.what();
        assert(msg.find("asio:{lcy::test_function}") != std::string::npos);
        assert(msg.find("Peer socket close") != std::string::npos);
    }
    assert(caught);
}

static void test_catch_as_std_exception()
{
    std::cout << "[test_catch_as_std_exception]\n";

    bool caught = false;
    try {
        lcy::system::error_code ec =
            detail::make_asio_error_code(error::already_open);
        detail::throw_asio_exception(ec, "ctx");
    } catch ( const std::exception& e ) {
        caught = true;
        std::string msg = e.what();
        assert(msg == "asio:{ctx}: Descriptor already open");
    }
    assert(caught);
}

static void test_throw_system_error()
{
    std::cout << "[test_throw_system_error]\n";

    bool caught = false;
    try {
        lcy::system::error_code ec(
            lcy::system::error::bad_file_descriptor);
        detail::throw_asio_exception(ec, "system_ctx");
    } catch ( const detail::asio_exception& e ) {
        caught = true;
        std::string msg = e.what();
        assert(msg.find("asio:{system_ctx}") != std::string::npos);
        assert(msg.find(strerror(EBADF)) != std::string::npos);
    }
    assert(caught);
}

int main()
{
    test_throw_asio_error();
    test_catch_as_std_exception();
    test_throw_system_error();

    std::cout << "throw_asio_exception tests passed\n";
    return 0;
}
