// test_http_version.cc
#include <cassert>
#include <iostream>
#include <string>

#include "lcy/bytra/http/version.hpp"

using namespace lcy::bytra::http;

static void test_version_roundtrip()
{
    std::cout << "[test_version_roundtrip]\n";

    assert(version_to_string(version::http_1_0) == "HTTP/1.0");
    assert(version_to_string(version::http_1_1) == "HTTP/1.1");

    version parsed = version::http_1_0;
    assert(version_from_string("HTTP/1.0", parsed));
    assert(parsed == version::http_1_0);
    assert(version_from_string("HTTP/1.1", parsed));
    assert(parsed == version::http_1_1);
}

static void test_invalid_version()
{
    std::cout << "[test_invalid_version]\n";

    assert(version_to_string(static_cast<version>(999)) == "");
    assert(version_to_string(static_cast<version>(999), "HTTP/1.1")
        == "HTTP/1.1");

    version parsed = version::http_1_1;
    assert(!version_from_string("HTTP/2.0", parsed));
    assert(parsed == version::http_1_1);
    assert(!version_from_string("http/1.1", parsed));
    assert(!version_from_string("HTTP/1.1 ", parsed));
    assert(!version_from_string("", parsed));
}

int main()
{
    test_version_roundtrip();
    test_invalid_version();

    std::cout << "http version tests passed\n";
    return 0;
}
