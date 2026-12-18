// test_http_method.cc
#include <cassert>
#include <iostream>
#include <string>

#include "lcy/bytra/http/method.hpp"

using namespace lcy::bytra::http;

static void test_all_methods_roundtrip()
{
    std::cout << "[test_all_methods_roundtrip]\n";

#define XX(xx_num, xx_name, xx_string)                                  \
    do {                                                                \
        assert(method::xx_name == xx_num);                              \
        assert(method_to_string(method::xx_name) == #xx_string);        \
        method parsed = method::get;                                    \
        assert(method_from_string(#xx_string, parsed));                 \
        assert(parsed == method::xx_name);                              \
    } while ( 0 );
    LCY_BYTRA_HTTP_METHOD_MAP(XX)
#undef XX
}

static void test_invalid_method()
{
    std::cout << "[test_invalid_method]\n";

    method parsed = method::get;
    assert(!method_from_string("get", parsed));
    assert(parsed == method::get);
    assert(!method_from_string("", parsed));
    assert(!method_from_string("GET ", parsed));
    assert(!method_from_string("UNKNOWN", parsed));

    assert(method_to_string(static_cast<method>(999)) == "");
    assert(method_to_string(static_cast<method>(999), "OTHER") == "OTHER");
    assert(method_to_string(method::post, "OTHER") == "POST");
}

int main()
{
    test_all_methods_roundtrip();
    test_invalid_method();

    std::cout << "http method tests passed\n";
    return 0;
}
