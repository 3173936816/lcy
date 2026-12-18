// test_http_message.cc
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <type_traits>

#include "lcy/bytra/flat_buffer.hpp"
#include "lcy/bytra/http/detail/message.hpp"

using namespace lcy::bytra;
using namespace lcy::bytra::http;

static void test_request_message()
{
    std::cout << "[test_request_message]\n";

    typedef detail::message<detail::request_tag, flat_buffer> request_message;
    request_message msg;

    assert(msg.is_request());
    assert(msg.get_version() == version::http_1_1);

    msg.set_version(version::http_1_0);
    assert(msg.get_version() == version::http_1_0);

    flat_buffer& body = msg.body_container();
    const char* text = "hello";
    auto view = body.prepare(5);
    std::memcpy(view.data(), text, 5);
    body.commit(5);
    assert(body.size() == 5);

    const request_message& cmsg = msg;
    const flat_buffer& cbody = cmsg.body_container();
    assert(cbody.size() == 5);
    assert(std::string(static_cast<const char*>(cbody.data()),
        cbody.size()) == "hello");

    static_assert(std::is_same<
        detail::message<detail::request_tag, flat_buffer>::is_request_type,
        detail::request_tag>::value, "request tag mismatch");
}

static void test_response_message()
{
    std::cout << "[test_response_message]\n";

    typedef detail::message<detail::response_tag, flat_buffer> response_message;
    response_message msg(version::http_1_0);

    assert(!msg.is_request());
    assert(msg.get_version() == version::http_1_0);

    msg.set_version(version::http_1_1);
    assert(msg.get_version() == version::http_1_1);
    assert(msg.body_container().size() == 0);

    const response_message& cmsg = msg;
    assert(cmsg.body_container().size() == 0);
}

int main()
{
    test_request_message();
    test_response_message();

    std::cout << "http message tests passed\n";
    return 0;
}
