// test_asio_error.cc
#include <cassert>
#include <cstring>
#include <iostream>
#include <netdb.h>
#include <string>

#include "lcy/system/error.hpp"
#include "lcy/asio/error.hpp"
#include "lcy/asio/detail/error.hpp"

using namespace lcy::asio;

static void test_asio_category()
{
    std::cout << "[test_asio_category]\n";

    const lcy::system::error_category& cat = detail::fetch_asio_category();
    assert(std::string(cat.name()) == "asio");

#define XX(xx_errnum, xx_custom_num, xx_errmsg)                         \
    do {                                                                \
        lcy::system::error_code ec =                                    \
            detail::make_asio_error_code(error::xx_errnum);             \
        assert(static_cast<int>(ec) == xx_custom_num);                  \
        assert(std::string(ec.get_category().name()) == "asio");        \
        assert(std::string(ec.message()) == #xx_errmsg);                \
    } while ( 0 );
    LCY_ASIO_ERROR_NUMBER_MAP(XX)
#undef XX

    lcy::system::error_code unknown =
        detail::make_asio_error_code(12345);
    assert(std::string(unknown.message()) == "Unknown error");
}

static void test_asio_error_code_values()
{
    std::cout << "[test_asio_error_code_values]\n";

    lcy::system::error_code success = detail::make_asio_error_code();
    assert(!success);
    assert(static_cast<int>(success) == 0);
    assert(success == detail::make_asio_error_code(error::success));

    lcy::system::error_code eof = detail::make_asio_error_code(error::eof);
    assert(static_cast<bool>(eof));
    assert(static_cast<int>(eof) == static_cast<int>(error::eof));
    assert(eof == detail::make_asio_error_code(error::eof));
    assert(eof != success);

    lcy::system::error_code abort =
        detail::make_asio_error_code(error::operation_abort);
    lcy::system::error_code already =
        detail::make_asio_error_code(error::already_open);
    assert(eof != abort);
    assert(already != abort);

    // Same numeric value with a different category must not compare equal.
    lcy::system::error_code sys_eof(static_cast<int>(error::eof));
    assert(eof != sys_eof);
}

static void test_resolver_category()
{
    std::cout << "[test_resolver_category]\n";

    const lcy::system::error_category& cat =
        detail::fetch_resolver_category();
    assert(std::string(cat.name()) == "asio resolver");

    lcy::system::error_code ec =
        detail::make_asio_resolver_error_code(EAI_NONAME);
    assert(static_cast<bool>(ec));
    assert(std::string(ec.get_category().name()) == "asio resolver");
    assert(std::string(ec.message()) == std::string(::gai_strerror(EAI_NONAME)));

    lcy::system::error_code success =
        detail::make_asio_resolver_error_code(0);
    assert(!success);
}

static void test_system_error_interface()
{
    std::cout << "[test_system_error_interface]\n";

    lcy::system::error_code ec(lcy::system::error::bad_file_descriptor);
    assert(static_cast<bool>(ec));
    assert(static_cast<int>(ec) == EBADF);
    assert(std::string(ec.message()) == std::string(::strerror(EBADF)));
    assert(std::string(ec.get_category().name()) == "system");

    lcy::system::error_code zero;
    assert(!zero);
    assert(zero == lcy::system::error_code(0));
    assert(ec != zero);
    assert(zero.message() != 0);
}

int main()
{
    test_asio_category();
    test_asio_error_code_values();
    test_resolver_category();
    test_system_error_interface();

    std::cout << "asio error tests passed\n";
    return 0;
}
