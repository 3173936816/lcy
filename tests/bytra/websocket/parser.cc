#include "lcy/bytra/websocket/message_parser.hpp"
#include "lcy/bytra/websocket/message.hpp"
#include "lcy/bytra/websocket/role.hpp"
#include "lcy/bytra/websocket/opcode.hpp"
#include "lcy/bytra/websocket/error.hpp"
#include "lcy/bytra/flat_buffer.hpp"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

using namespace lcy::bytra;
using namespace lcy::bytra::websocket;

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

static std::string buf_to_string(const flat_buffer& b)
{
    return std::string(static_cast<const char*>(b.data()), b.size());
}

static std::string masked_hello_frame()
{
    const unsigned char raw[] = {
        0x81, 0x85, 0x37, 0xfa, 0x21, 0x3d,
        0x7f, 0x9f, 0x4d, 0x51, 0x58
    };

    return std::string(reinterpret_cast<const char*>(raw), sizeof(raw));
}

static std::string make_frame(bool fin, opcode op, const std::string& payload)
{
    std::string frame;
    unsigned char b0 = static_cast<unsigned char>(op);
    if ( fin ) {
        b0 = static_cast<unsigned char>(b0 | 0x80);
    }

    frame.push_back(static_cast<char>(b0));
    frame.push_back(static_cast<char>(payload.size()));
    frame += payload;

    return frame;
}

static void test_client_parses_unmasked_text()
{
    std::cout << "[client parses unmasked text]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = {
        static_cast<char>(0x81), 0x03, 'a', 'b', 'c'
    };

    std::size_t n = parser.parse(frame, sizeof(frame), m, ec);

    expect_size(n, sizeof(frame), "consumed bytes");
    expect_true(!ec, "ec success");
    expect_true(m.get_opcode() == opcode::text, "opcode text");
    expect_str(buf_to_string(m.body_container()), "abc", "body");

    std::cout << "  ok\n";
}

static void test_server_parses_masked_text()
{
    std::cout << "[server parses masked text]\n";

    message_parser<flat_buffer> parser(role::server);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame = masked_hello_frame();
    std::size_t n = parser.parse(frame.data(), frame.size(), m, ec);

    expect_size(n, frame.size(), "consumed bytes");
    expect_true(!ec, "ec success");
    expect_true(m.get_opcode() == opcode::text, "opcode text");
    expect_str(buf_to_string(m.body_container()), "Hello", "body");

    std::cout << "  ok\n";
}

static void test_client_rejects_masked_server_frame()
{
    std::cout << "[client rejects masked server frame]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame = masked_hello_frame();
    parser.parse(frame.data(), frame.size(), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_mask, "invalid_mask");

    std::cout << "  ok\n";
}

static void test_server_rejects_unmasked_client_frame()
{
    std::cout << "[server rejects unmasked client frame]\n";

    message_parser<flat_buffer> parser(role::server);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { static_cast<char>(0x81), 0x03, 'a', 'b', 'c' };
    parser.parse(frame, sizeof(frame), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_mask, "invalid_mask");

    std::cout << "  ok\n";
}

static void test_rejects_rsv_bits()
{
    std::cout << "[rejects rsv bits]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = {
        static_cast<char>(0xC1), 0x03, 'a', 'b', 'c'
    };

    parser.parse(frame, sizeof(frame), m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_rejects_unknown_opcode()
{
    std::cout << "[rejects unknown opcode]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { static_cast<char>(0x83), 0x00 };
    parser.parse(frame, sizeof(frame), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_rejects_stray_continuation()
{
    std::cout << "[rejects stray continuation]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { static_cast<char>(0x80), 0x00 };
    parser.parse(frame, sizeof(frame), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_rejects_fragmented_control_frame()
{
    std::cout << "[rejects fragmented control frame]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { static_cast<char>(0x09), 0x00 };
    parser.parse(frame, sizeof(frame), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_rejects_oversized_control_frame()
{
    std::cout << "[rejects oversized control frame]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame;
    frame.push_back(static_cast<char>(0x89));
    frame.push_back(static_cast<char>(0x7E));
    frame.push_back(0x00);
    frame.push_back(static_cast<char>(0x7E));
    frame.append(126, 'x');

    parser.parse(frame.data(), frame.size(), m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_rejects_non_minimal_16bit_length()
{
    std::cout << "[rejects non-minimal 16 bit length]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame;
    frame.push_back(static_cast<char>(0x82));
    frame.push_back(static_cast<char>(0x7E));
    frame.push_back(0x00);
    frame.push_back(static_cast<char>(0x7D));
    frame.append(125, 'x');

    parser.parse(frame.data(), frame.size(), m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_rejects_non_minimal_64bit_length()
{
    std::cout << "[rejects non-minimal 64 bit length]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    unsigned char raw[] = {
        0x82, 0x7F,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF
    };

    parser.parse(reinterpret_cast<const char*>(raw), sizeof(raw), m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_rejects_64bit_length_msb()
{
    std::cout << "[rejects 64 bit length with msb set]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    unsigned char raw[] = {
        0x82, 0x7F,
        0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };

    parser.parse(reinterpret_cast<const char*>(raw), sizeof(raw), m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_accepts_16bit_length_boundary()
{
    std::cout << "[accepts 16 bit length boundary]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame;
    frame.push_back(static_cast<char>(0x82));
    frame.push_back(static_cast<char>(0x7E));
    frame.push_back(0x00);
    frame.push_back(static_cast<char>(0x7E));
    frame.append(126, 'x');

    std::size_t n = parser.parse(frame.data(), frame.size(), m, ec);

    expect_size(n, frame.size(), "consumed bytes");
    expect_true(!ec, "ec success");
    expect_true(m.get_opcode() == opcode::binary, "opcode binary");
    expect_size(m.body_container().size(), 126, "body size 126");

    std::cout << "  ok\n";
}

static void test_accepts_65535_16bit_length()
{
    std::cout << "[accepts 65535 16 bit length]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame;
    frame.push_back(static_cast<char>(0x82));
    frame.push_back(static_cast<char>(0x7E));
    frame.push_back(static_cast<char>(0xFF));
    frame.push_back(static_cast<char>(0xFF));
    frame.append(65535, 'x');

    std::size_t n = parser.parse(frame.data(), frame.size(), m, ec);

    expect_size(n, frame.size(), "consumed");
    expect_true(!ec, "ec success");
    expect_size(m.body_container().size(), 65535, "body 65535");

    std::cout << "  ok\n";
}

static void test_accepts_65536_64bit_length()
{
    std::cout << "[accepts 65536 64 bit length]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame;
    frame.push_back(static_cast<char>(0x82));
    frame.push_back(static_cast<char>(0x7F));
    frame.push_back(0x00);
    frame.push_back(0x00);
    frame.push_back(0x00);
    frame.push_back(0x00);
    frame.push_back(0x00);
    frame.push_back(0x01);
    frame.push_back(0x00);
    frame.push_back(0x00);
    frame.append(65536, 'x');

    std::size_t n = parser.parse(frame.data(), frame.size(), m, ec);

    expect_size(n, frame.size(), "consumed");
    expect_true(!ec, "ec success");
    expect_size(m.body_container().size(), 65536, "body 65536");

    std::cout << "  ok\n";
}

static void test_frame_limit_exact()
{
    std::cout << "[frame limit exact]\n";

    message_parser<flat_buffer> parser(role::client);
    parser.set_max_frame_size(3);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { static_cast<char>(0x81), 0x03, 'a', 'b', 'c' };
    parser.parse(frame, sizeof(frame), m, ec);

    expect_true(!ec, "ec success");
    expect_size(m.body_container().size(), 3, "body 3");

    std::cout << "  ok\n";
}

static void test_message_limit_exact()
{
    std::cout << "[message limit exact]\n";

    message_parser<flat_buffer> parser(role::client);
    parser.set_max_message_size(3);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { static_cast<char>(0x81), 0x03, 'a', 'b', 'c' };
    parser.parse(frame, sizeof(frame), m, ec);

    expect_true(!ec, "ec success");
    expect_size(m.body_container().size(), 3, "body 3");

    std::cout << "  ok\n";
}

static void test_frame_limit()
{
    std::cout << "[frame limit]\n";

    message_parser<flat_buffer> parser(role::client);
    parser.set_max_frame_size(2);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { static_cast<char>(0x81), 0x03, 'a', 'b', 'c' };
    parser.parse(frame, sizeof(frame), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::frame_too_large, "frame_too_large");

    std::cout << "  ok\n";
}

static void test_message_limit()
{
    std::cout << "[message limit]\n";

    message_parser<flat_buffer> parser(role::client);
    parser.set_max_message_size(2);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { static_cast<char>(0x81), 0x03, 'a', 'b', 'c' };
    parser.parse(frame, sizeof(frame), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::message_too_large, "message_too_large");

    std::cout << "  ok\n";
}

static void test_zero_limit_is_unlimited()
{
    std::cout << "[zero limit is unlimited]\n";

    message_parser<flat_buffer> parser(role::client);
    parser.set_max_frame_size(0);
    parser.set_max_message_size(0);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame;
    frame.push_back(static_cast<char>(0x82));
    frame.push_back(static_cast<char>(0x7E));
    frame.push_back(0x00);
    frame.push_back(static_cast<char>(0x7E));
    frame.append(126, 'x');

    parser.parse(frame.data(), frame.size(), m, ec);

    expect_true(!ec, "ec success");
    expect_size(m.body_container().size(), 126, "body size 126");

    std::cout << "  ok\n";
}

static void test_byte_by_byte_masked_frame()
{
    std::cout << "[byte by byte masked frame]\n";

    message_parser<flat_buffer> parser(role::server);
    message<flat_buffer> m;
    std::string frame = masked_hello_frame();

    for ( std::size_t i = 0; i < frame.size(); ++i ) {
        lcy::system::error_code ec;
        std::size_t n = parser.parse(frame.data() + i, 1, m, ec);

        expect_size(n, 1, "consumed one byte");

        if ( i + 1 < frame.size() ) {
            expect_ec(ec, lcy::bytra::websocket::error::wait_more, "wait_more");
        } else {
            expect_true(!ec, "final success");
        }
    }

    expect_str(buf_to_string(m.body_container()), "Hello", "body");

    std::cout << "  ok\n";
}

static void test_split_header_and_payload()
{
    std::cout << "[split header and payload]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char header[] = { static_cast<char>(0x81), 0x03 };
    const char payload[] = { 'a', 'b', 'c' };

    std::size_t n = parser.parse(header, sizeof(header), m, ec);
    expect_size(n, sizeof(header), "header consumed");
    expect_ec(ec, lcy::bytra::websocket::error::wait_more, "wait_more after header");
    expect_size(m.body_container().size(), 0, "no body yet");

    n = parser.parse(payload, sizeof(payload), m, ec);
    expect_size(n, sizeof(payload), "payload consumed");
    expect_true(!ec, "ec success");
    expect_str(buf_to_string(m.body_container()), "abc", "body");

    std::cout << "  ok\n";
}

static void test_parse_header_then_body()
{
    std::cout << "[parse header then body]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = {
        static_cast<char>(0x81), 0x03, 'a', 'b', 'c'
    };

    std::size_t n = parser.parse_header(frame, sizeof(frame), m, ec);
    expect_size(n, 2, "header consumed");
    expect_true(!ec, "header success");
    expect_size(m.body_container().size(), 0, "no body yet");

    n = parser.parse_body(frame + 2, 3, m, ec);
    expect_size(n, 3, "body consumed");
    expect_true(!ec, "body success");
    expect_str(buf_to_string(m.body_container()), "abc", "body");

    std::cout << "  ok\n";
}

static void test_parse_body_invalid_state()
{
    std::cout << "[parse body invalid state]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { 'a' };
    parser.parse_body(frame, sizeof(frame), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_state, "invalid_state");

    std::cout << "  ok\n";
}

static void test_parse_header_invalid_state_mid_message()
{
    std::cout << "[parse header invalid state mid message]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { static_cast<char>(0x01), 0x03, 'a', 'b', 'c' };
    parser.parse_header(frame, sizeof(frame), m, ec);
    expect_true(!ec, "header success");

    parser.parse_header(frame, sizeof(frame), m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_state, "invalid_state");

    std::cout << "  ok\n";
}

static void test_reset()
{
    std::cout << "[reset]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    const char frame[] = { static_cast<char>(0x81), 0x03, 'a', 'b', 'c' };
    parser.parse(frame, sizeof(frame), m, ec);
    expect_true(!ec, "first success");
    expect_size(parser.get_parsed_bytes(), sizeof(frame), "parsed bytes");

    parser.reset();
    expect_size(parser.get_parsed_bytes(), 0, "parsed bytes after reset");

    message<flat_buffer> m2;
    const char frame2[] = { static_cast<char>(0x82), 0x02, 'h', 'i' };
    parser.parse(frame2, sizeof(frame2), m2, ec);
    expect_true(!ec, "second success");
    expect_true(m2.get_opcode() == opcode::binary, "binary");
    expect_str(buf_to_string(m2.body_container()), "hi", "body");

    std::cout << "  ok\n";
}

static void test_fragmented_text_message()
{
    std::cout << "[fragmented text message]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string buffer =
        make_frame(false, opcode::text, "Hel")
        + make_frame(false, opcode::continuation, "lo")
        + make_frame(true, opcode::continuation, "!");

    std::size_t n = parser.parse(buffer.data(), buffer.size(), m, ec);

    expect_size(n, buffer.size(), "consumed all");
    expect_true(!ec, "ec success");
    expect_true(m.get_opcode() == opcode::text, "text");
    expect_str(buf_to_string(m.body_container()), "Hello!", "body");

    std::cout << "  ok\n";
}

static void test_fragmented_binary_message()
{
    std::cout << "[fragmented binary message]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string buffer =
        make_frame(false, opcode::binary, "ab")
        + make_frame(true, opcode::continuation, "cd");

    parser.parse(buffer.data(), buffer.size(), m, ec);

    expect_true(!ec, "ec success");
    expect_true(m.get_opcode() == opcode::binary, "binary");
    expect_str(buf_to_string(m.body_container()), "abcd", "body");

    std::cout << "  ok\n";
}

static void test_control_frame_interleaved_in_fragmentation()
{
    std::cout << "[control frame interleaved in fragmentation]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string data = make_frame(false, opcode::text, "Hel");
    std::string control = make_frame(true, opcode::ping, "p");
    std::string tail = make_frame(true, opcode::continuation, "lo");
    std::string buffer = data + control + tail;

    std::size_t n = parser.parse(buffer.data(), buffer.size(), m, ec);

    expect_size(n, data.size() + control.size(), "stopped after control");
    expect_ec(ec, lcy::bytra::websocket::error::control_frame_ready, "control ready");
    expect_true(
        parser.get_control_frame().get_opcode() == opcode::ping, "ping");
    expect_str(parser.get_control_frame().get_payload(), "p", "ping payload");
    expect_str(buf_to_string(m.body_container()), "Hel", "partial body");

    n = parser.parse(buffer.data() + n, buffer.size() - n, m, ec);

    expect_true(!ec, "message success");
    expect_str(buf_to_string(m.body_container()), "Hello", "full body");

    std::cout << "  ok\n";
}

static void test_new_data_frame_during_fragmentation_rejected()
{
    std::cout << "[new data frame during fragmentation rejected]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string buffer =
        make_frame(false, opcode::text, "a")
        + make_frame(true, opcode::text, "b");

    parser.parse(buffer.data(), buffer.size(), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_ping_at_message_start()
{
    std::cout << "[ping at message start]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string ping = make_frame(true, opcode::ping, "abc");
    std::string text = make_frame(true, opcode::text, "hi");
    std::string buffer = ping + text;

    std::size_t n = parser.parse(buffer.data(), buffer.size(), m, ec);

    expect_size(n, ping.size(), "consumed ping");
    expect_ec(ec, lcy::bytra::websocket::error::control_frame_ready, "control ready");
    expect_str(parser.get_control_frame().get_payload(), "abc",
        "ping payload");

    n = parser.parse(buffer.data() + n, buffer.size() - n, m, ec);

    expect_true(!ec, "text success");
    expect_str(buf_to_string(m.body_container()), "hi", "text body");

    std::cout << "  ok\n";
}

static void test_multiple_control_frames_one_event_each()
{
    std::cout << "[multiple control frames one event each]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string ping = make_frame(true, opcode::ping, "a");
    std::string pong = make_frame(true, opcode::pong, "b");
    std::string buffer = ping + pong;

    std::size_t n = parser.parse(buffer.data(), buffer.size(), m, ec);
    expect_size(n, ping.size(), "first consumed");
    expect_ec(ec, lcy::bytra::websocket::error::control_frame_ready, "first control");
    expect_true(
        parser.get_control_frame().get_opcode() == opcode::ping, "ping");

    n = parser.parse(buffer.data() + n, buffer.size() - n, m, ec);
    expect_size(n, pong.size(), "second consumed");
    expect_ec(ec, lcy::bytra::websocket::error::control_frame_ready, "second control");
    expect_true(
        parser.get_control_frame().get_opcode() == opcode::pong, "pong");

    std::cout << "  ok\n";
}

static std::string close_payload(int code, const std::string& reason)
{
    std::string payload;
    payload.push_back(static_cast<char>(( code >> 8 ) & 0xFF));
    payload.push_back(static_cast<char>(code & 0xFF));
    payload += reason;

    return payload;
}

static void test_close_frame_with_code_and_reason()
{
    std::cout << "[close frame with code and reason]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame = make_frame(true, opcode::close,
        close_payload(1000, "bye"));

    parser.parse(frame.data(), frame.size(), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::control_frame_ready, "control ready");
    expect_true(parser.get_control_frame().has_close_code(), "has code");
    expect_true(parser.get_control_frame().get_close_code()
        == close_code::normal_closure, "code 1000");
    std::string reason;
    parser.get_control_frame().get_close_reason(reason);
    expect_str(reason, "bye", "reason");

    std::cout << "  ok\n";
}

static void test_close_frame_without_code()
{
    std::cout << "[close frame without code]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame = make_frame(true, opcode::close, "");

    parser.parse(frame.data(), frame.size(), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::control_frame_ready, "control ready");
    expect_true(!parser.get_control_frame().has_close_code(), "no code");

    std::cout << "  ok\n";
}

static void test_close_frame_one_byte_payload_rejected()
{
    std::cout << "[close frame one byte payload rejected]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame = make_frame(true, opcode::close, std::string(1, 'x'));

    parser.parse(frame.data(), frame.size(), m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_close_frame_invalid_code_rejected()
{
    std::cout << "[close frame invalid code rejected]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame = make_frame(true, opcode::close,
        close_payload(1005, ""));

    parser.parse(frame.data(), frame.size(), m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_close_code, "invalid_close_code");

    std::cout << "  ok\n";
}

static void test_close_frame_custom_code_accepted()
{
    std::cout << "[close frame custom code accepted]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame = make_frame(true, opcode::close,
        close_payload(3000, ""));

    parser.parse(frame.data(), frame.size(), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::control_frame_ready, "control ready");
    expect_true(static_cast<int>(
        parser.get_control_frame().get_close_code()) == 3000, "code 3000");

    std::cout << "  ok\n";
}

static void test_close_reason_invalid_utf8_rejected()
{
    std::cout << "[close reason invalid utf8 rejected]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string payload = close_payload(1000, "");
    payload.push_back(static_cast<char>(0xFF));
    std::string frame = make_frame(true, opcode::close, payload);

    parser.parse(frame.data(), frame.size(), m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_utf8, "invalid_utf8");

    std::cout << "  ok\n";
}

static void test_text_invalid_utf8_rejected()
{
    std::cout << "[text invalid utf8 rejected]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string payload(1, static_cast<char>(0xFF));
    std::string frame = make_frame(true, opcode::text, payload);

    parser.parse(frame.data(), frame.size(), m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_utf8, "invalid_utf8");

    std::cout << "  ok\n";
}

static void test_utf8_split_across_fragments_accepted()
{
    std::cout << "[utf8 split across fragments accepted]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string first(1, static_cast<char>(0xC3));
    std::string second(1, static_cast<char>(0xA9));
    std::string buffer =
        make_frame(false, opcode::text, first)
        + make_frame(true, opcode::continuation, second);

    parser.parse(buffer.data(), buffer.size(), m, ec);

    expect_true(!ec, "ec success");
    expect_size(m.body_container().size(), 2, "two bytes");

    std::cout << "  ok\n";
}

static void test_utf8_invalid_across_fragments_rejected()
{
    std::cout << "[utf8 invalid across fragments rejected]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string first(1, static_cast<char>(0xC3));
    std::string second(1, static_cast<char>(0x28));
    std::string buffer =
        make_frame(false, opcode::text, first)
        + make_frame(true, opcode::continuation, second);

    parser.parse(buffer.data(), buffer.size(), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::invalid_utf8, "invalid_utf8");

    std::cout << "  ok\n";
}

static void test_message_limit_across_fragments()
{
    std::cout << "[message limit across fragments]\n";

    message_parser<flat_buffer> parser(role::client);
    parser.set_max_message_size(4);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string buffer =
        make_frame(false, opcode::text, "abc")
        + make_frame(true, opcode::continuation, "de");

    parser.parse(buffer.data(), buffer.size(), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::message_too_large, "message_too_large");

    std::cout << "  ok\n";
}

static void test_frame_limit_on_continuation()
{
    std::cout << "[frame limit on continuation]\n";

    message_parser<flat_buffer> parser(role::client);
    parser.set_max_frame_size(2);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string buffer =
        make_frame(false, opcode::text, "ab")
        + make_frame(true, opcode::continuation, "abc");

    parser.parse(buffer.data(), buffer.size(), m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::frame_too_large, "frame_too_large");

    std::cout << "  ok\n";
}

static void test_empty_text_message()
{
    std::cout << "[empty text message]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string frame = make_frame(true, opcode::text, "");

    parser.parse(frame.data(), frame.size(), m, ec);

    expect_true(!ec, "ec success");
    expect_size(m.body_container().size(), 0, "empty body");

    std::cout << "  ok\n";
}

static void test_two_messages_one_event_each()
{
    std::cout << "[two messages one event each]\n";

    message_parser<flat_buffer> parser(role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::string first = make_frame(true, opcode::text, "hi");
    std::string second = make_frame(true, opcode::text, "yo");
    std::string buffer = first + second;

    std::size_t n = parser.parse(buffer.data(), buffer.size(), m, ec);
    expect_size(n, first.size(), "first consumed");
    expect_true(!ec, "first success");
    expect_str(buf_to_string(m.body_container()), "hi", "first body");

    message<flat_buffer> m2;
    n = parser.parse(buffer.data() + n, buffer.size() - n, m2, ec);
    expect_size(n, second.size(), "second consumed");
    expect_true(!ec, "second success");
    expect_str(buf_to_string(m2.body_container()), "yo", "second body");

    std::cout << "  ok\n";
}

int main()
{
    test_client_parses_unmasked_text();
    test_server_parses_masked_text();
    test_client_rejects_masked_server_frame();
    test_server_rejects_unmasked_client_frame();
    test_rejects_rsv_bits();
    test_rejects_unknown_opcode();
    test_rejects_stray_continuation();
    test_rejects_fragmented_control_frame();
    test_rejects_oversized_control_frame();
    test_rejects_non_minimal_16bit_length();
    test_rejects_non_minimal_64bit_length();
    test_rejects_64bit_length_msb();
    test_accepts_16bit_length_boundary();
    test_accepts_65535_16bit_length();
    test_accepts_65536_64bit_length();
    test_frame_limit();
    test_frame_limit_exact();
    test_message_limit_exact();
    test_message_limit();
    test_zero_limit_is_unlimited();
    test_byte_by_byte_masked_frame();
    test_split_header_and_payload();
    test_parse_header_then_body();
    test_parse_body_invalid_state();
    test_parse_header_invalid_state_mid_message();
    test_reset();

    test_fragmented_text_message();
    test_fragmented_binary_message();
    test_control_frame_interleaved_in_fragmentation();
    test_new_data_frame_during_fragmentation_rejected();
    test_ping_at_message_start();
    test_multiple_control_frames_one_event_each();
    test_close_frame_with_code_and_reason();
    test_close_frame_without_code();
    test_close_frame_one_byte_payload_rejected();
    test_close_frame_invalid_code_rejected();
    test_close_frame_custom_code_accepted();
    test_close_reason_invalid_utf8_rejected();
    test_text_invalid_utf8_rejected();
    test_utf8_split_across_fragments_accepted();
    test_utf8_invalid_across_fragments_rejected();
    test_message_limit_across_fragments();
    test_frame_limit_on_continuation();
    test_empty_text_message();
    test_two_messages_one_event_each();

    std::cout << "\nall websocket parser tests passed\n";
    return 0;
}
