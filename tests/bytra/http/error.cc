// test_http_error.cc
#include <cassert>
#include <cstring>
#include <exception>
#include <iostream>
#include <string>

#include "lcy/bytra/http/http.hpp"
#include "lcy/bytra/http/detail/error.hpp"
#include "lcy/bytra/http/detail/throw_http_exception.hpp"

using namespace lcy::bytra::http;

static void test_http_category()
{
    std::cout << "[test_http_category]\n";

    const lcy::system::error_category& cat = detail::fetch_http_category();
    assert(std::string(cat.name()) == "bytra.http");

#define XX(xx_errnum, xx_custom_num, xx_errmsg)                         \
    do {                                                                \
        lcy::system::error_code ec =                                    \
            detail::make_http_error_code(error::xx_errnum);             \
        assert(static_cast<int>(ec) == xx_custom_num);                  \
        assert(std::string(ec.get_category().name()) == "bytra.http");  \
        assert(std::string(ec.message()) == #xx_errmsg);                \
    } while ( 0 );
    LCY_BYTRA_HTTP_ERROR_NUMBER_MAP(XX)
#undef XX

    lcy::system::error_code unknown =
        detail::make_http_error_code(12345);
    assert(std::string(unknown.message()) == "Unknown error");
}

static void test_http_error_compare()
{
    std::cout << "[test_http_error_compare]\n";

    lcy::system::error_code success = detail::make_http_error_code();
    assert(!success);
    assert(success == detail::make_http_error_code(error::success));

    lcy::system::error_code wait_more =
        detail::make_http_error_code(error::wait_more);
    assert(wait_more);
    assert(wait_more != success);
    assert(wait_more == detail::make_http_error_code(error::wait_more));
    assert(wait_more != detail::make_http_error_code(error::invalid_state));

    // Same integer value in the system category is a different error.
    lcy::system::error_code sys_wait(static_cast<int>(error::wait_more));
    assert(wait_more != sys_wait);
}

static void test_throw_http_exception()
{
    std::cout << "[test_throw_http_exception]\n";

    bool caught = false;
    try {
        detail::throw_http_exception(
            detail::make_http_error_code(error::invalid_header),
            "lcy::test_http");
    } catch ( const detail::http_exception& e ) {
        caught = true;
        std::string msg = e.what();
        assert(msg == "http:{lcy::test_http}: Invalid header");
    }
    assert(caught);

    caught = false;
    try {
        detail::throw_http_exception(
            detail::make_http_error_code(error::invalid_body),
            "ctx");
    } catch ( const std::exception& e ) {
        caught = true;
        assert(std::string(e.what()) == "http:{ctx}: Invalid body");
    }
    assert(caught);
}

int main()
{
    test_http_category();
    test_http_error_compare();
    test_throw_http_exception();

    std::cout << "http error tests passed\n";
    return 0;
}
