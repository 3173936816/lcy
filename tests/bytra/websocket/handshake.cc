#include "lcy/bytra/websocket/handshake.hpp"
#include "lcy/bytra/websocket/error.hpp"
#include "lcy/bytra/flat_buffer.hpp"
#include "lcy/bytra/http/request.hpp"
#include "lcy/bytra/http/response.hpp"
#include "lcy/bytra/http/method.hpp"
#include "lcy/bytra/http/status.hpp"
#include "lcy/bytra/http/version.hpp"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <list>
#include <string>

using namespace lcy::bytra;
using namespace lcy::bytra::http;
using namespace lcy::bytra::websocket;

typedef std::list<std::string> protocols_t;

static void expect_true(bool cond, const char* msg)
{
    if ( !cond ) {
        std::cerr << "FAIL: " << msg << "\n";
        std::abort();
    }
}

static void expect_size(std::size_t got, std::size_t want, const char* msg)
{
    if ( got != want ) {
        std::cerr << "FAIL: " << msg << "\n  got : " << got
                  << "\n  want: " << want << "\n";
        std::abort();
    }
}

static void expect_str(const std::string& got, const std::string& want,
                       const char* msg)
{
    if ( got != want ) {
        std::cerr << "FAIL: " << msg << "\n  got : [" << got
                  << "]\n  want: [" << want << "]\n";
        std::abort();
    }
}

static void expect_ec(const lcy::system::error_code& ec,
                      websocket::error want, const char* msg)
{
    if ( static_cast<int>(ec) != static_cast<int>(want) ) {
        std::cerr << "FAIL: " << msg << "\n  got ec=" << static_cast<int>(ec)
                  << "\n  want=" << static_cast<int>(want) << "\n";
        std::abort();
    }
}

static std::string field(const request<flat_buffer>& req, const char* name)
{
    auto it = req.get_field(name);
    if ( it == req.field_end() ) {
        return std::string();
    }

    return it->second;
}

static std::string field(const response<flat_buffer>& res, const char* name)
{
    auto it = res.get_field(name);
    if ( it == res.field_end() ) {
        return std::string();
    }

    return it->second;
}

static request<flat_buffer> make_valid_request()
{
    request<flat_buffer> req;
    req.set_method(method::get);
    req.set_target("/chat");
    req.set_version(version::http_1_1);
    req.set_field("Host", "example.com");
    req.set_field("Upgrade", "websocket");
    req.set_field("Connection", "Upgrade");
    req.set_field("Sec-WebSocket-Key", "dGhlIHNhbXBsZSBub25jZQ==");
    req.set_field("Sec-WebSocket-Version", "13");

    return req;
}

static void test_accept_key_rfc_vector()
{
    std::cout << "[accept key rfc vector]\n";

    std::string accept;
    make_accept_key("dGhlIHNhbXBsZSBub25jZQ==", accept);
    expect_str(accept, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", "rfc accept");

    std::cout << "  ok\n";
}

static void test_valid_request_accepted()
{
    std::cout << "[valid request accepted]\n";

    request<flat_buffer> req = make_valid_request();
    lcy::system::error_code ec;

    expect_true(is_upgrade_request(req, ec), "accepted");
    expect_true(!ec, "ec success");

    std::cout << "  ok\n";
}

static void test_rejects_wrong_method()
{
    std::cout << "[rejects wrong method]\n";

    request<flat_buffer> req = make_valid_request();
    req.set_method(method::post);

    lcy::system::error_code ec;
    expect_true(!is_upgrade_request(req, ec), "rejected");
    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_rejects_http_1_0()
{
    std::cout << "[rejects http 1.0]\n";

    request<flat_buffer> req = make_valid_request();
    req.set_version(version::http_1_0);

    lcy::system::error_code ec;
    expect_true(!is_upgrade_request(req, ec), "rejected");
    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_rejects_missing_host()
{
    std::cout << "[rejects missing host]\n";

    request<flat_buffer> req = make_valid_request();
    req.remove_fields("Host");

    lcy::system::error_code ec;
    expect_true(!is_upgrade_request(req, ec), "rejected");
    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_rejects_missing_upgrade()
{
    std::cout << "[rejects missing upgrade]\n";

    request<flat_buffer> req = make_valid_request();
    req.remove_fields("Upgrade");

    lcy::system::error_code ec;
    expect_true(!is_upgrade_request(req, ec), "rejected");
    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_rejects_wrong_upgrade_token()
{
    std::cout << "[rejects wrong upgrade token]\n";

    request<flat_buffer> req = make_valid_request();
    req.remove_fields("Upgrade");
    req.set_field("Upgrade", "h2c");

    lcy::system::error_code ec;
    expect_true(!is_upgrade_request(req, ec), "rejected");
    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_rejects_missing_connection()
{
    std::cout << "[rejects missing connection]\n";

    request<flat_buffer> req = make_valid_request();
    req.remove_fields("Connection");

    lcy::system::error_code ec;
    expect_true(!is_upgrade_request(req, ec), "rejected");
    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_rejects_wrong_connection_token()
{
    std::cout << "[rejects wrong connection token]\n";

    request<flat_buffer> req = make_valid_request();
    req.remove_fields("Connection");
    req.set_field("Connection", "keep-alive");

    lcy::system::error_code ec;
    expect_true(!is_upgrade_request(req, ec), "rejected");
    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_accepts_case_insensitive_tokens()
{
    std::cout << "[accepts case insensitive tokens]\n";

    request<flat_buffer> req = make_valid_request();
    req.remove_fields("Upgrade");
    req.remove_fields("Connection");
    req.set_field("Upgrade", "WebSocket");
    req.set_field("Connection", "keep-alive, Upgrade");

    lcy::system::error_code ec;
    expect_true(is_upgrade_request(req, ec), "accepted");
    expect_true(!ec, "ec success");

    std::cout << "  ok\n";
}

static void test_rejects_wrong_version()
{
    std::cout << "[rejects wrong version]\n";

    request<flat_buffer> req = make_valid_request();
    req.remove_fields("Sec-WebSocket-Version");
    req.set_field("Sec-WebSocket-Version", "12");

    lcy::system::error_code ec;
    expect_true(!is_upgrade_request(req, ec), "rejected");
    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_rejects_malformed_key()
{
    std::cout << "[rejects malformed key]\n";

    const char* keys[] = {
        "not-base64!",
        "AAAAAAAAAAAAAAAAAAAA",
        "AAAAAAAAAAAAAAAAAAAAAAAA=",
        ""
    };

    for ( const char* key : keys ) {
        request<flat_buffer> req = make_valid_request();
        req.remove_fields("Sec-WebSocket-Key");
        req.set_field("Sec-WebSocket-Key", key);

        lcy::system::error_code ec;
        expect_true(!is_upgrade_request(req, ec), "rejected");
        expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake,
            "invalid_handshake");
    }

    std::cout << "  ok\n";
}

static void test_rejects_request_with_body()
{
    std::cout << "[rejects request with body]\n";

    request<flat_buffer> req = make_valid_request();
    auto view = req.body_container().prepare(1);
    std::memcpy(view.data(), "x", 1);
    req.body_container().commit(1);

    lcy::system::error_code ec;
    expect_true(!is_upgrade_request(req, ec), "rejected");
    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_make_upgrade_request()
{
    std::cout << "[make upgrade request]\n";

    request<flat_buffer> req;
    lcy::system::error_code ec;

    make_upgrade_request(req, "/chat", "example.com",
        protocols_t{ "chat", "superchat" }, "dGhlIHNhbXBsZSBub25jZQ==", ec);

    expect_true(!ec, "ec success");
    expect_true(req.get_method() == method::get, "GET");
    expect_str(req.get_target(), "/chat", "target");
    expect_true(req.get_version() == version::http_1_1, "1.1");
    expect_str(field(req, "Host"), "example.com", "host");
    expect_str(field(req, "Upgrade"), "websocket", "upgrade");
    expect_str(field(req, "Connection"), "Upgrade", "connection");
    expect_str(field(req, "Sec-WebSocket-Version"), "13", "version");
    expect_str(field(req, "Sec-WebSocket-Key"),
        "dGhlIHNhbXBsZSBub25jZQ==", "key");
    expect_str(field(req, "Sec-WebSocket-Protocol"),
        "chat, superchat", "protocols");

    expect_true(is_upgrade_request(req, ec), "valid request");
    expect_true(!ec, "request ec success");

    std::cout << "  ok\n";
}

static void test_make_upgrade_request_generates_key()
{
    std::cout << "[make upgrade request generates key]\n";

    request<flat_buffer> req;
    lcy::system::error_code ec;

    make_upgrade_request(req, "/", "example.com", protocols_t(), ec);

    expect_true(!ec, "ec success");

    std::string key = field(req, "Sec-WebSocket-Key");
    expect_size(key.size(), 24, "key base64 length");

    expect_true(is_upgrade_request(req, ec), "valid generated request");
    expect_true(!ec, "request ec success");

    std::cout << "  ok\n";
}

static void test_make_upgrade_response_selects_subprotocol()
{
    std::cout << "[make upgrade response selects subprotocol]\n";

    request<flat_buffer> req = make_valid_request();
    req.set_field("Sec-WebSocket-Protocol", "chat, superchat");

    response<flat_buffer> res;
    lcy::system::error_code ec;

    std::string selected;
    make_upgrade_response(req, res, protocols_t{ "superchat", "other" },
        selected, ec);

    expect_true(!ec, "ec success");
    expect_str(selected, "superchat", "selected");
    expect_true(res.get_status() == status::switching_protocols, "101");
    expect_str(field(res, "Upgrade"), "websocket", "upgrade");
    expect_str(field(res, "Connection"), "Upgrade", "connection");
    expect_str(field(res, "Sec-WebSocket-Accept"),
        "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", "accept");
    expect_str(field(res, "Sec-WebSocket-Protocol"),
        "superchat", "protocol header");

    std::cout << "  ok\n";
}

static void test_make_upgrade_response_no_match()
{
    std::cout << "[make upgrade response no match]\n";

    request<flat_buffer> req = make_valid_request();
    req.set_field("Sec-WebSocket-Protocol", "chat");

    response<flat_buffer> res;
    lcy::system::error_code ec;

    std::string selected;
    make_upgrade_response(req, res, protocols_t{ "other" }, selected, ec);

    expect_true(!ec, "ec success");
    expect_str(selected, "", "no selection");
    expect_true(res.get_field("Sec-WebSocket-Protocol") == res.field_end(),
        "no protocol header");

    std::cout << "  ok\n";
}

static void test_make_upgrade_response_rejects_invalid_request()
{
    std::cout << "[make upgrade response rejects invalid request]\n";

    request<flat_buffer> req = make_valid_request();
    req.set_method(method::post);

    response<flat_buffer> res;
    lcy::system::error_code ec;

    std::string selected;
    make_upgrade_response(req, res, protocols_t(), selected, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_verify_upgrade_response()
{
    std::cout << "[verify upgrade response]\n";

    request<flat_buffer> req;
    lcy::system::error_code ec;
    make_upgrade_request(req, "/chat", "example.com",
        protocols_t{ "chat", "superchat" }, "dGhlIHNhbXBsZSBub25jZQ==", ec);
    expect_true(!ec, "request built");

    response<flat_buffer> res;
    std::string selected;
    make_upgrade_response(req, res, protocols_t{ "chat" }, selected, ec);
    expect_true(!ec, "response built");
    expect_str(selected, "chat", "selected");

    std::string verified;
    verify_upgrade_response(req, res, verified, ec);

    expect_true(!ec, "verify success");
    expect_str(verified, "chat", "verified protocol");

    std::cout << "  ok\n";
}

static void test_verify_rejects_wrong_status()
{
    std::cout << "[verify rejects wrong status]\n";

    request<flat_buffer> req = make_valid_request();
    response<flat_buffer> res;
    lcy::system::error_code ec;
    std::string selected;
    make_upgrade_response(req, res, protocols_t(), selected, ec);
    expect_true(!ec, "response built");

    res.set_status(status::ok);
    std::string verified;
    verify_upgrade_response(req, res, verified, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_verify_rejects_wrong_accept()
{
    std::cout << "[verify rejects wrong accept]\n";

    request<flat_buffer> req = make_valid_request();
    response<flat_buffer> res;
    lcy::system::error_code ec;
    std::string selected;
    make_upgrade_response(req, res, protocols_t(), selected, ec);
    expect_true(!ec, "response built");

    res.remove_fields("Sec-WebSocket-Accept");
    res.set_field("Sec-WebSocket-Accept", "wrong");
    std::string verified;
    verify_upgrade_response(req, res, verified, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_verify_rejects_extensions()
{
    std::cout << "[verify rejects extensions]\n";

    request<flat_buffer> req = make_valid_request();
    response<flat_buffer> res;
    lcy::system::error_code ec;
    std::string selected;
    make_upgrade_response(req, res, protocols_t(), selected, ec);
    expect_true(!ec, "response built");

    res.set_field("Sec-WebSocket-Extensions", "permessage-deflate");
    std::string verified;
    verify_upgrade_response(req, res, verified, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_verify_rejects_unoffered_protocol()
{
    std::cout << "[verify rejects unoffered protocol]\n";

    request<flat_buffer> req = make_valid_request();
    response<flat_buffer> res;
    lcy::system::error_code ec;
    std::string selected;
    make_upgrade_response(req, res, protocols_t(), selected, ec);
    expect_true(!ec, "response built");

    res.set_field("Sec-WebSocket-Protocol", "chat");
    std::string verified;
    verify_upgrade_response(req, res, verified, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

static void test_verify_rejects_multiple_protocols()
{
    std::cout << "[verify rejects multiple protocols]\n";

    request<flat_buffer> req = make_valid_request();
    req.set_field("Sec-WebSocket-Protocol", "chat, superchat");

    response<flat_buffer> res;
    lcy::system::error_code ec;
    std::string selected;
    make_upgrade_response(req, res, protocols_t(), selected, ec);
    expect_true(!ec, "response built");

    res.remove_fields("Sec-WebSocket-Protocol");
    res.set_field("Sec-WebSocket-Protocol", "chat, superchat");
    std::string verified;
    verify_upgrade_response(req, res, verified, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_handshake, "invalid_handshake");

    std::cout << "  ok\n";
}

int main()
{
    test_accept_key_rfc_vector();
    test_valid_request_accepted();
    test_rejects_wrong_method();
    test_rejects_http_1_0();
    test_rejects_missing_host();
    test_rejects_missing_upgrade();
    test_rejects_wrong_upgrade_token();
    test_rejects_missing_connection();
    test_rejects_wrong_connection_token();
    test_accepts_case_insensitive_tokens();
    test_rejects_wrong_version();
    test_rejects_malformed_key();
    test_rejects_request_with_body();
    test_make_upgrade_request();
    test_make_upgrade_request_generates_key();
    test_make_upgrade_response_selects_subprotocol();
    test_make_upgrade_response_no_match();
    test_make_upgrade_response_rejects_invalid_request();
    test_verify_upgrade_response();
    test_verify_rejects_wrong_status();
    test_verify_rejects_wrong_accept();
    test_verify_rejects_extensions();
    test_verify_rejects_unoffered_protocol();
    test_verify_rejects_multiple_protocols();

    std::cout << "\nall websocket handshake tests passed\n";
    return 0;
}
