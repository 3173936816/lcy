// test_http_parser_random.cc
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "lcy/bytra/flat_buffer.hpp"
#include "lcy/bytra/http/request.hpp"
#include "lcy/bytra/http/response.hpp"
#include "lcy/bytra/http/request_parser.hpp"
#include "lcy/bytra/http/response_parser.hpp"
#include "lcy/bytra/http/method.hpp"
#include "lcy/bytra/http/status.hpp"
#include "lcy/bytra/http/version.hpp"
#include "lcy/bytra/http/error.hpp"

using namespace lcy::bytra;
using namespace lcy::bytra::http;

namespace {

std::string buffer_to_string(const flat_buffer& buffer)
{
    if ( buffer.size() == 0 ) {
        return std::string();
    }
    return std::string(
        static_cast<const char*>(buffer.data()), buffer.size());
}

std::string random_ascii(std::mt19937& rng, std::size_t len,
    const std::string& alphabet)
{
    std::uniform_int_distribution<std::size_t> dist(0, alphabet.size() - 1);
    std::string s;
    s.reserve(len);
    for ( std::size_t i = 0; i < len; ++i ) {
        s.push_back(alphabet[dist(rng)]);
    }
    return s;
}

std::string random_body(std::mt19937& rng, std::size_t len)
{
    std::uniform_int_distribution<int> dist(0, 255);
    std::string body;
    body.reserve(len);
    for ( std::size_t i = 0; i < len; ++i ) {
        body.push_back(static_cast<char>(dist(rng)));
    }
    return body;
}

std::string to_hex_chunk_size(std::size_t n, bool upper)
{
    const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    if ( n == 0 ) {
        return "0";
    }
    std::string out;
    while ( n > 0 ) {
        out.push_back(digits[n & 0xF]);
        n >>= 4;
    }
    std::reverse(out.begin(), out.end());
    return out;
}

template <typename Parser, typename Message>
void feed_random_fragments(std::mt19937& rng,
    const std::string& wire, Parser& parser, Message& message,
    lcy::system::error_code& ec)
{
    std::uniform_int_distribution<int> piece_dist(1, 13);
    std::uniform_int_distribution<int> append_coin(0, 1);

    std::string pending;
    std::size_t next = 0;
    bool done = false;
    ec = lcy::system::error_code();

    while ( !done ) {
        if ( pending.empty()
                || ( next < wire.size() && append_coin(rng) == 0 ) ) {
            std::size_t take = piece_dist(rng);
            if ( take > wire.size() - next ) {
                take = wire.size() - next;
            }
            pending.append(wire, next, take);
            next += take;
        }

        if ( pending.empty() ) {
            assert(next == wire.size());
            break;
        }

        std::size_t consumed = parser.parse(
            pending.data(), pending.size(), message, ec);
        assert(consumed <= pending.size());
        pending.erase(0, consumed);

        if ( ec == lcy::bytra::http::error::success ) {
            done = true;
            break;
        }

        assert(ec == lcy::bytra::http::error::wait_more);

        if ( consumed == 0 ) {
            assert(next < wire.size());
            std::size_t take = piece_dist(rng);
            if ( take > wire.size() - next ) {
                take = wire.size() - next;
            }
            pending.append(wire, next, take);
            next += take;
        }
    }

    assert(done);
    assert(next == wire.size());
    assert(pending.empty());
    assert(ec == lcy::bytra::http::error::success);
}

struct generated_message
{
    std::string wire;
    std::vector<std::pair<std::string, std::string> > fields;
    std::string body;

    method req_method;
    std::string target;
    status resp_status;
    std::string reason;
    version http_version;
};

void append_headers(std::string& wire, std::mt19937& rng,
    std::vector<std::pair<std::string, std::string> >& fields,
    bool chunked, std::size_t body_size)
{
    {
        std::uniform_int_distribution<int> header_count_dist(0, 5);

        fields.push_back(std::make_pair("Host", "example.com"));
        wire += "Host: example.com\r\n";

        int extra = header_count_dist(rng);
        for ( int i = 0; i < extra; ++i ) {
            std::string name = "X-Random-" + std::to_string(i);
            std::string value = random_ascii(rng,
                1 + (rng() % 16), "abcdefghijklmnopqrstuvwxyz"
                "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.:=");
            fields.push_back(std::make_pair(name, value));
            wire += name + ": " + value + "\r\n";
        }

        if ( chunked ) {
            fields.push_back(std::make_pair(
                "Transfer-Encoding", "chunked"));
            wire += "Transfer-Encoding: chunked\r\n";
        } else if ( body_size > 0 || (rng() % 2) == 0 ) {
            fields.push_back(std::make_pair(
                "Content-Length", std::to_string(body_size)));
            wire += "Content-Length: " + std::to_string(body_size) + "\r\n";
        }
    }
}

generated_message generate_request(std::mt19937& rng)
{
    static const method methods[] = {
        method::get, method::post, method::put, method::head,
        method::delete_, method::patch, method::options, method::connect
    };

    generated_message msg;
    msg.req_method = methods[rng() % (sizeof(methods) / sizeof(methods[0]))];
    msg.target = "/" + random_ascii(rng, 1 + (rng() % 20),
        "abcdefghijklmnopqrstuvwxyz0123456789/_-.");
    msg.http_version = (rng() % 2) == 0
        ? version::http_1_0 : version::http_1_1;
    bool chunked = (rng() % 2) == 0;
    msg.body = random_body(rng, rng() % 400);

    msg.wire = method_to_string(msg.req_method) + " " + msg.target
        + " " + version_to_string(msg.http_version) + "\r\n";

    append_headers(msg.wire, rng, msg.fields, chunked, msg.body.size());
    msg.wire += "\r\n";

    if ( chunked ) {
        std::size_t pos = 0;
        while ( pos < msg.body.size() ) {
            std::size_t remain = msg.body.size() - pos;
            std::size_t take = 1 + (rng() % remain);
            if ( take > 37 ) {
                take = 37;
            }
            msg.wire += to_hex_chunk_size(take, (rng() % 2) == 0);
            if ( rng() % 4 == 0 ) {
                msg.wire += ";ext=" + random_ascii(rng, 3,
                    "abcdefghijklmnopqrstuvwxyz0123456789");
            }
            msg.wire += "\r\n";
            msg.wire.append(msg.body, pos, take);
            msg.wire += "\r\n";
            pos += take;
        }
        msg.wire += "0\r\n";

        // Optional trailer fields.
        int trailer_count = static_cast<int>(rng() % 3);
        for ( int i = 0; i < trailer_count; ++i ) {
            std::string name = "X-Trailer-" + std::to_string(i);
            std::string value = random_ascii(rng, 1 + (rng() % 10),
                "abcdefghijklmnopqrstuvwxyz0123456789");
            msg.fields.push_back(std::make_pair(name, value));
            msg.wire += name + ": " + value + "\r\n";
        }
        msg.wire += "\r\n";
    } else {
        msg.wire += msg.body;
    }

    return msg;
}

generated_message generate_response(std::mt19937& rng)
{
    static const status statuses[] = {
        status::ok, status::created, status::no_content,
        status::moved_permanently, status::not_found,
        status::internal_server_error, status::service_unavailable
    };

    generated_message msg;
    msg.resp_status = statuses[rng() % (sizeof(statuses) / sizeof(statuses[0]))];
    msg.http_version = (rng() % 2) == 0
        ? version::http_1_0 : version::http_1_1;
    msg.reason = (rng() % 3) == 0
        ? random_ascii(rng, 1 + (rng() % 12), "ABCDEFGHIJKLMNOPQRSTUVWXYZ ")
        : status_to_reason(msg.resp_status);
    bool chunked = (rng() % 2) == 0;
    msg.body = random_body(rng, rng() % 400);

    msg.wire = version_to_string(msg.http_version) + " "
        + status_to_string(msg.resp_status) + " " + msg.reason + "\r\n";

    append_headers(msg.wire, rng, msg.fields, chunked, msg.body.size());
    msg.wire += "\r\n";

    if ( chunked ) {
        std::size_t pos = 0;
        while ( pos < msg.body.size() ) {
            std::size_t remain = msg.body.size() - pos;
            std::size_t take = 1 + (rng() % remain);
            if ( take > 31 ) {
                take = 31;
            }
            msg.wire += to_hex_chunk_size(take, (rng() % 2) == 0);
            msg.wire += "\r\n";
            msg.wire.append(msg.body, pos, take);
            msg.wire += "\r\n";
            pos += take;
        }
        msg.wire += "0\r\n\r\n";
    } else {
        msg.wire += msg.body;
    }

    return msg;
}

void check_fields(const lcy::bytra::http::detail::header_fields& fields,
    const std::vector<std::pair<std::string, std::string> >& expected)
{
    std::size_t count = 0;
    for ( auto it = fields.field_begin(); it != fields.field_end(); ++it ) {
        assert(count < expected.size());
        assert(it->first == expected[count].first);
        assert(it->second == expected[count].second);
        ++count;
    }
    assert(count == expected.size());

    for ( const auto& field : expected ) {
        auto it = fields.get_field(field.first);
        assert(it != fields.field_end());
        assert(it->second == field.second);
    }
}

void test_random_requests()
{
    std::cout << "[test_random_requests]\n";

    std::mt19937 rng(424242u);
    for ( int i = 0; i < 200; ++i ) {
        generated_message gm = generate_request(rng);

        request_parser<flat_buffer> parser;
        request<flat_buffer> req;
        lcy::system::error_code ec;
        feed_random_fragments(rng, gm.wire, parser, req, ec);

        assert(req.get_method() == gm.req_method);
        assert(req.get_target() == gm.target);
        assert(req.get_version() == gm.http_version);
        check_fields(req, gm.fields);
        assert(buffer_to_string(req.body_container()) == gm.body);
        assert(parser.get_parsed_bytes() == gm.wire.size());
    }
}

void test_random_responses()
{
    std::cout << "[test_random_responses]\n";

    std::mt19937 rng(242424u);
    for ( int i = 0; i < 200; ++i ) {
        generated_message gm = generate_response(rng);

        response_parser<flat_buffer> parser;
        response<flat_buffer> resp;
        lcy::system::error_code ec;
        feed_random_fragments(rng, gm.wire, parser, resp, ec);

        assert(resp.get_status() == gm.resp_status);
        assert(resp.get_reason() == gm.reason);
        assert(resp.get_version() == gm.http_version);
        check_fields(resp, gm.fields);
        assert(buffer_to_string(resp.body_container()) == gm.body);
        assert(parser.get_parsed_bytes() == gm.wire.size());
    }
}

void test_random_garbage()
{
    std::cout << "[test_random_garbage]\n";

    std::mt19937 rng(777u);
    const std::string alphabet =
        "GET POST / HTTP/1.1\r\n:;abcdefghijklmnopqrstuvwxyz0123456789";

    for ( int i = 0; i < 300; ++i ) {
        std::size_t len = rng() % 80;
        std::string wire = random_ascii(rng, len, alphabet);

        request_parser<flat_buffer> parser;
        request<flat_buffer> req;
        lcy::system::error_code ec;
        std::size_t consumed = parser.parse(
            wire.data(), wire.size(), req, ec);
        assert(consumed <= wire.size());
    }
}

}   // namespace

int main()
{
    test_random_requests();
    test_random_responses();
    test_random_garbage();

    std::cout << "http parser random tests passed\n";
    return 0;
}
