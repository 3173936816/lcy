// test_http_status.cc
#include <cassert>
#include <iostream>
#include <string>

#include "lcy/bytra/http/status.hpp"

using namespace lcy::bytra::http;

static void test_all_statuses_roundtrip()
{
    std::cout << "[test_all_statuses_roundtrip]\n";

#define XX(xx_code, xx_name, xx_string)                                 \
    do {                                                                \
        assert(status::xx_name == xx_code);                             \
        assert(status_to_string(status::xx_name) == #xx_code);          \
        assert(status_to_reason(status::xx_name) == #xx_string);        \
        status parsed = status::ok;                                     \
        assert(status_from_string(#xx_code, parsed));                   \
        assert(parsed == status::xx_name);                              \
    } while ( 0 );
    LCY_BYTRA_HTTP_STATUS_MAP(XX)
#undef XX
}

static void test_invalid_status()
{
    std::cout << "[test_invalid_status]\n";

    status parsed = status::ok;
    assert(!status_from_string("999", parsed));
    assert(parsed == status::ok);
    assert(!status_from_string("99", parsed));
    assert(!status_from_string("abc", parsed));
    assert(!status_from_string("", parsed));

    assert(status_to_reason(static_cast<status>(999)) == "");
    assert(status_to_reason(static_cast<status>(999), "Unknown") == "Unknown");
    assert(status_to_reason(status::created, "Unknown") == "Created");
    assert(status_to_string(static_cast<status>(999)) == "999");
}

int main()
{
    test_all_statuses_roundtrip();
    test_invalid_status();

    std::cout << "http status tests passed\n";
    return 0;
}
