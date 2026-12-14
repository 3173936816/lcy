#include "lcy/bytra/websocket/stream.hpp"
#include "lcy/bytra/websocket/handshake.hpp"
#include "lcy/bytra/websocket/message.hpp"
#include "lcy/bytra/websocket/control_frame.hpp"
#include "lcy/bytra/websocket/error.hpp"
#include "lcy/bytra/websocket/detail/error.hpp"
#include "lcy/bytra/flat_buffer.hpp"
#include "lcy/bytra/http/request.hpp"
#include "lcy/bytra/http/response.hpp"
#include "lcy/bytra/http/request_parser.hpp"
#include "lcy/bytra/http/response_parser.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iostream>
#include <list>
#include <string>

using namespace lcy::bytra;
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

static std::string buf_str(const flat_buffer& buffer)
{
    return std::string(static_cast<const char*>(buffer.data()),
        buffer.size());
}

static std::string unmasked_frame(bool fin, opcode op,
    const std::string& payload)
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

static std::string masked_frame(bool fin, opcode op,
    const std::string& payload, std::uint32_t mask)
{
    std::string frame;
    unsigned char b0 = static_cast<unsigned char>(op);
    if ( fin ) {
        b0 = static_cast<unsigned char>(b0 | 0x80);
    }

    unsigned char key[4];
    key[0] = static_cast<unsigned char>(( mask >> 24 ) & 0xFF);
    key[1] = static_cast<unsigned char>(( mask >> 16 ) & 0xFF);
    key[2] = static_cast<unsigned char>(( mask >> 8 ) & 0xFF);
    key[3] = static_cast<unsigned char>(mask & 0xFF);

    frame.push_back(static_cast<char>(b0));
    frame.push_back(static_cast<char>(
        0x80 | static_cast<unsigned char>(payload.size())));
    frame.append(reinterpret_cast<const char*>(key), 4);

    for ( std::size_t i = 0; i < payload.size(); ++i ) {
        frame.push_back(static_cast<char>(
            static_cast<unsigned char>(payload[i]) ^ key[i & 3]));
    }

    return frame;
}

static std::string close_payload(int code, const std::string& reason)
{
    std::string payload;
    payload.push_back(static_cast<char>(( code >> 8 ) & 0xFF));
    payload.push_back(static_cast<char>(code & 0xFF));
    payload += reason;

    return payload;
}

template <typename Message>
static void set_body(Message& message, const std::string& body)
{
    auto view = message.body_container().prepare(body.size());
    if ( !body.empty() ) {
        std::memcpy(view.data(), body.data(), body.size());
    }
    message.body_container().commit(body.size());
}

class mock_socket
{
public:
    void push(const std::string& piece)
    {
        incoming_.push_back(piece);
    }

    void set_read_error(lcy::system::error_code ec)
    {
        read_error_ = ec;
        has_read_error_ = true;
    }

    void set_write_error(lcy::system::error_code ec)
    {
        write_error_ = ec;
        has_write_error_ = true;
    }

    void clear_write_error()
    {
        write_error_ = lcy::system::error_code();
        has_write_error_ = false;
    }

    template <typename MutableBufferView>
    std::size_t read_some(MutableBufferView view, lcy::system::error_code& ec)
    {
        ++read_calls_;

        if ( has_read_error_ ) {
            ec = read_error_;
            return 0;
        }

        if ( incoming_.empty() ) {
            ec = detail::make_websocket_error_code(
                lcy::bytra::websocket::error::closed);
            return 0;
        }

        std::string& front = incoming_.front();
        std::size_t n = front.size();
        if ( n > view.length() ) {
            n = view.length();
        }

        std::memcpy(view.data(), front.data(), n);

        if ( n == front.size() ) {
            incoming_.pop_front();
        } else {
            front.erase(0, n);
        }

        ec = lcy::system::error_code();
        return n;
    }

    template <typename ConstBufferView>
    std::size_t write_some(ConstBufferView view, lcy::system::error_code& ec)
    {
        ++write_calls_;

        if ( has_write_error_ ) {
            ec = write_error_;
            return 0;
        }

        written_.append(static_cast<const char*>(view.data()), view.length());
        ec = lcy::system::error_code();
        return view.length();
    }

    template <
        typename MutableBufferView,
        typename Handler
    >
    void async_read_some(MutableBufferView view, Handler handler)
    {
        ++read_calls_;

        if ( has_read_error_ ) {
            handler(read_error_, 0);
            return;
        }

        if ( incoming_.empty() ) {
            handler(detail::make_websocket_error_code(
                lcy::bytra::websocket::error::closed), 0);
            return;
        }

        std::string& front = incoming_.front();
        std::size_t n = front.size();
        if ( n > view.length() ) {
            n = view.length();
        }

        std::memcpy(view.data(), front.data(), n);

        if ( n == front.size() ) {
            incoming_.pop_front();
        } else {
            front.erase(0, n);
        }

        handler(lcy::system::error_code(), n);
    }

    template <
        typename ConstBufferView,
        typename Handler
    >
    void async_write_some(ConstBufferView view, Handler handler)
    {
        ++write_calls_;

        if ( has_write_error_ ) {
            handler(write_error_, 0);
            return;
        }

        written_.append(static_cast<const char*>(view.data()), view.length());
        handler(lcy::system::error_code(), view.length());
    }

    int read_calls() const { return read_calls_; }
    int write_calls() const { return write_calls_; }
    const std::string& written() const { return written_; }
    void clear_written() { written_.clear(); }

private:
    std::deque<std::string> incoming_;
    std::string written_;
    int read_calls_ = 0;
    int write_calls_ = 0;
    lcy::system::error_code read_error_;
    lcy::system::error_code write_error_;
    bool has_read_error_ = false;
    bool has_write_error_ = false;
};

class fixed_mask_generator
{
public:
    fixed_mask_generator() : value_(0) {}
    explicit fixed_mask_generator(std::uint32_t value) : value_(value) {}

    std::uint32_t operator()()
    {
        return value_;
    }

private:
    std::uint32_t value_;
};

typedef stream<mock_socket, flat_buffer,
    lcy::bytra::websocket::detail::random_mask_generator>
    server_stream_type;
typedef stream<mock_socket, flat_buffer, fixed_mask_generator>
    client_stream_type;

static std::string masked_hello_frame()
{
    return masked_frame(true, opcode::text, "Hello", 0x37FA213D);
}

static void test_server_reads_masked_text()
{
    std::cout << "[server reads masked text]\n";

    mock_socket sock;
    std::string frame = masked_hello_frame();
    sock.push(frame);

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    std::size_t n = s.read(m, ec);

    expect_size(n, frame.size(), "consumed");
    expect_true(!ec, "ec success");
    expect_str(buf_str(m.body_container()), "Hello", "body");

    std::cout << "  ok\n";
}

static void test_client_reads_unmasked_text()
{
    std::cout << "[client reads unmasked text]\n";

    mock_socket sock;
    std::string frame = unmasked_frame(true, opcode::text, "Hello");
    sock.push(frame);

    client_stream_type s(sock, role::client);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    s.read(m, ec);

    expect_true(!ec, "ec success");
    expect_str(buf_str(m.body_container()), "Hello", "body");

    std::cout << "  ok\n";
}

static void test_client_write_masks_payload()
{
    std::cout << "[client write masks payload]\n";

    mock_socket sock;
    client_stream_type s(sock, role::client);
    s.set_mask_generator(fixed_mask_generator(0x01020304));

    message<flat_buffer> m(opcode::text);
    set_body(m, "Hi");

    lcy::system::error_code ec;
    std::size_t n = s.write(m, ec);

    expect_size(n, 8, "frame size");
    expect_true(!ec, "ec success");

    std::string expected;
    expected.push_back(static_cast<char>(0x81));
    expected.push_back(static_cast<char>(0x82));
    expected.push_back(0x01);
    expected.push_back(0x02);
    expected.push_back(0x03);
    expected.push_back(0x04);
    expected.push_back(static_cast<char>(0x48 ^ 0x01));
    expected.push_back(static_cast<char>(0x69 ^ 0x02));

    expect_str(sock.written(), expected, "masked frame");

    std::cout << "  ok\n";
}

static void test_server_write_does_not_mask()
{
    std::cout << "[server write does not mask]\n";

    mock_socket sock;
    server_stream_type s(sock, role::server);

    message<flat_buffer> m(opcode::text);
    set_body(m, "Hi");

    lcy::system::error_code ec;
    std::size_t n = s.write(m, ec);

    expect_size(n, 4, "frame size");
    expect_true(!ec, "ec success");
    expect_str(sock.written(),
        unmasked_frame(true, opcode::text, "Hi"), "frame");

    std::cout << "  ok\n";
}

static void test_auto_pong()
{
    std::cout << "[auto pong]\n";

    mock_socket sock;
    std::string ping = masked_frame(true, opcode::ping, "p", 0x01020304);
    std::string text = masked_frame(true, opcode::text, "hi", 0x05060708);
    sock.push(ping + text);

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    s.read(m, ec);

    expect_true(!ec, "ec success");
    expect_str(buf_str(m.body_container()), "hi", "body");
    expect_str(sock.written(),
        unmasked_frame(true, opcode::pong, "p"), "pong");

    std::cout << "  ok\n";
}

static void test_auto_pong_disabled()
{
    std::cout << "[auto pong disabled]\n";

    mock_socket sock;
    std::string ping = masked_frame(true, opcode::ping, "p", 0x01020304);
    std::string text = masked_frame(true, opcode::text, "hi", 0x05060708);
    sock.push(ping + text);

    server_stream_type s(sock, role::server);
    s.set_auto_pong(false);

    message<flat_buffer> m;
    lcy::system::error_code ec;

    s.read(m, ec);

    expect_true(!ec, "ec success");
    expect_str(buf_str(m.body_container()), "hi", "body");
    expect_str(sock.written(), "", "no pong");

    std::cout << "  ok\n";
}

static void test_client_auto_pong_is_masked()
{
    std::cout << "[client auto pong is masked]\n";

    mock_socket sock;
    std::string ping = unmasked_frame(true, opcode::ping, "p");
    std::string text = unmasked_frame(true, opcode::text, "hi");
    sock.push(ping + text);

    client_stream_type s(sock, role::client);
    s.set_mask_generator(fixed_mask_generator(0x01020304));

    message<flat_buffer> m;
    lcy::system::error_code ec;

    s.read(m, ec);

    expect_true(!ec, "ec success");
    expect_str(buf_str(m.body_container()), "hi", "body");

    std::string expected;
    expected.push_back(static_cast<char>(0x8A));
    expected.push_back(static_cast<char>(0x81));
    expected.push_back(0x01);
    expected.push_back(0x02);
    expected.push_back(0x03);
    expected.push_back(0x04);
    expected.push_back(static_cast<char>(0x70 ^ 0x01));

    expect_str(sock.written(), expected, "masked pong");

    std::cout << "  ok\n";
}

static void test_auto_close()
{
    std::cout << "[auto close]\n";

    mock_socket sock;
    std::string close = masked_frame(true, opcode::close,
        close_payload(1000, "bye"), 0x01020304);
    sock.push(close);

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    s.read(m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::closed, "closed");
    expect_true(s.get_close_code() == close_code::normal_closure, "code");
    expect_str(sock.written(),
        unmasked_frame(true, opcode::close, close_payload(1000, "")),
        "close echo");

    std::cout << "  ok\n";
}

static void test_auto_close_disabled_handler_echo()
{
    std::cout << "[auto close disabled handler echo]\n";

    mock_socket sock;
    std::string close = masked_frame(true, opcode::close,
        close_payload(1000, ""), 0x01020304);
    sock.push(close);

    server_stream_type s(sock, role::server);
    s.set_auto_close(false);

    message<flat_buffer> m;
    lcy::system::error_code ec;
    lcy::system::error_code close_ec;
    int close_calls = 0;

    s.read(m, [&](const control_frame& frame) {
        if ( frame.get_opcode() == opcode::close ) {
            ++close_calls;
            s.close(close_code::normal_closure, "", close_ec);
        }
    }, ec);

    expect_ec(ec, lcy::bytra::websocket::error::closed, "closed");
    expect_size(close_calls, 1, "handler called once");
    expect_true(!close_ec, "manual close succeeds");
    expect_str(sock.written(),
        unmasked_frame(true, opcode::close, close_payload(1000, "")),
        "manual echo");

    std::size_t written = sock.written().size();
    std::size_t n = s.close(close_code::normal_closure, "", ec);
    expect_true(!ec, "repeat close idempotent");
    expect_size(n, 0, "repeat close writes nothing");
    expect_size(sock.written().size(), written, "no extra bytes");

    message<flat_buffer> m2;
    s.write(m2, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_state, "write after close");

    std::cout << "  ok\n";
}

static void test_close_after_closed_without_echo_rejected()
{
    std::cout << "[close after closed without echo rejected]\n";

    mock_socket sock;
    std::string close = masked_frame(true, opcode::close,
        close_payload(1000, ""), 0x01020304);
    sock.push(close);

    server_stream_type s(sock, role::server);
    s.set_auto_close(false);

    message<flat_buffer> m;
    lcy::system::error_code ec;

    s.read(m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::closed, "closed");
    expect_str(sock.written(), "", "no echo");

    s.close(close_code::normal_closure, "", ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_state, "close rejected");

    control_frame close_frame;
    make_close(close_code::normal_closure, "", close_frame);
    s.write_control(close_frame, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_state, "write_control rejected");

    message<flat_buffer> m2;
    s.write(m2, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_state, "write rejected");

    s.read(m2, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_state, "read rejected");

    std::cout << "  ok\n";
}

static void test_control_handler()
{
    std::cout << "[control handler]\n";

    mock_socket sock;
    std::string ping = masked_frame(true, opcode::ping, "p", 0x01020304);
    std::string text = masked_frame(true, opcode::text, "hi", 0x05060708);
    sock.push(ping + text);

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    int ping_count = 0;
    std::string ping_payload;

    s.read(m, [&](const control_frame& frame) {
        if ( frame.get_opcode() == opcode::ping ) {
            ++ping_count;
            ping_payload = frame.get_payload();
        }
    }, ec);

    expect_true(!ec, "ec success");
    expect_size(ping_count, 1, "one ping");
    expect_str(ping_payload, "p", "ping payload");
    expect_str(buf_str(m.body_container()), "hi", "body");

    std::cout << "  ok\n";
}

static void test_initiated_close_and_peer_close()
{
    std::cout << "[initiated close and peer close]\n";

    mock_socket sock;
    client_stream_type s(sock, role::client);
    s.set_mask_generator(fixed_mask_generator(0x01020304));

    lcy::system::error_code ec;
    std::size_t n = s.close(close_code::normal_closure, "bye", ec);

    expect_true(!ec, "close sent");
    expect_size(n, 11, "close frame size");

    std::string expected;
    expected.push_back(static_cast<char>(0x88));
    expected.push_back(static_cast<char>(0x85));
    expected.push_back(0x01);
    expected.push_back(0x02);
    expected.push_back(0x03);
    expected.push_back(0x04);
    expected.push_back(static_cast<char>(0x03 ^ 0x01));
    expected.push_back(static_cast<char>(0xE8 ^ 0x02));
    expected.push_back(static_cast<char>('b' ^ 0x03));
    expected.push_back(static_cast<char>('y' ^ 0x04));
    expected.push_back(static_cast<char>('e' ^ 0x01));

    expect_str(sock.written(), expected, "masked close");

    message<flat_buffer> m;
    s.write(m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_state, "write after close sent");

    std::string peer_close = unmasked_frame(true, opcode::close,
        close_payload(1000, ""));
    sock.push(peer_close);
    sock.clear_written();

    s.read(m, ec);

    expect_ec(ec, lcy::bytra::websocket::error::closed, "peer close");
    expect_true(s.get_close_code() == close_code::normal_closure, "code");
    expect_str(sock.written(), "", "no echo after initiated close");

    std::cout << "  ok\n";
}

static void test_close_is_idempotent()
{
    std::cout << "[close is idempotent]\n";

    mock_socket sock;
    server_stream_type s(sock, role::server);

    lcy::system::error_code ec;
    s.close(close_code::normal_closure, "", ec);
    expect_true(!ec, "first close");

    std::size_t written = sock.written().size();

    std::size_t n = s.close(close_code::normal_closure, "", ec);
    expect_true(!ec, "second close success");
    expect_size(n, 0, "second close writes nothing");
    expect_size(sock.written().size(), written, "no extra bytes");

    std::cout << "  ok\n";
}

static void test_leftover_buffered_frames()
{
    std::cout << "[leftover buffered frames]\n";

    mock_socket sock;
    sock.push(unmasked_frame(true, opcode::text, "hi")
        + unmasked_frame(true, opcode::text, "yo"));

    client_stream_type s(sock, role::client);
    message<flat_buffer> m1;
    lcy::system::error_code ec;

    s.read(m1, ec);
    expect_true(!ec, "first success");
    expect_str(buf_str(m1.body_container()), "hi", "first body");
    expect_size(sock.read_calls(), 1, "one read");

    message<flat_buffer> m2;
    s.read(m2, ec);
    expect_true(!ec, "second success");
    expect_str(buf_str(m2.body_container()), "yo", "second body");
    expect_size(sock.read_calls(), 1, "second parsed from buffer");

    std::cout << "  ok\n";
}

static void test_frame_limit()
{
    std::cout << "[frame limit]\n";

    mock_socket sock;
    sock.push(masked_frame(true, opcode::text, "abc", 0x01020304));

    server_stream_type s(sock, role::server);
    s.set_max_frame_size(2);

    message<flat_buffer> m;
    lcy::system::error_code ec;

    s.read(m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::frame_too_large, "frame_too_large");

    std::cout << "  ok\n";
}

static void test_write_invalid_utf8_text_rejected()
{
    std::cout << "[write invalid utf8 text rejected]\n";

    mock_socket sock;
    server_stream_type s(sock, role::server);

    message<flat_buffer> m(opcode::text);
    set_body(m, std::string(1, static_cast<char>(0xFF)));

    lcy::system::error_code ec;
    std::size_t n = s.write(m, ec);

    expect_size(n, 0, "nothing written");
    expect_ec(ec, lcy::bytra::websocket::error::invalid_utf8, "invalid_utf8");
    expect_str(sock.written(), "", "no bytes");

    std::cout << "  ok\n";
}

static void test_stream_message_limit()
{
    std::cout << "[stream message limit]\n";

    mock_socket sock;
    sock.push(masked_frame(true, opcode::text, "abc", 0x01020304));

    server_stream_type s(sock, role::server);
    s.set_max_message_size(2);

    message<flat_buffer> m;
    lcy::system::error_code ec;

    s.read(m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::message_too_large, "message_too_large");

    std::cout << "  ok\n";
}

static void test_socket_error_propagates()
{
    std::cout << "[socket error propagates]\n";

    mock_socket sock;
    sock.set_read_error(
        detail::make_websocket_error_code(
            lcy::bytra::websocket::error::invalid_frame));

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    s.read(m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_read_after_close_invalid_state()
{
    std::cout << "[read after close invalid state]\n";

    mock_socket sock;
    sock.push(masked_frame(true, opcode::close, close_payload(1000, ""),
        0x01020304));

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;
    lcy::system::error_code ec;

    s.read(m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::closed, "closed");

    s.read(m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_state, "invalid_state");

    std::cout << "  ok\n";
}

static void test_throwing_overload()
{
    std::cout << "[throwing overload]\n";

    mock_socket sock;
    sock.set_read_error(
        detail::make_websocket_error_code(
            lcy::bytra::websocket::error::invalid_frame));

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;

    bool threw = false;
    try {
        s.read(m);
    } catch ( const std::exception& ) {
        threw = true;
    }

    expect_true(threw, "threw");

    std::cout << "  ok\n";
}

static void test_async_read_text()
{
    std::cout << "[async read text]\n";

    mock_socket sock;
    std::string frame = unmasked_frame(true, opcode::text, "hi");
    sock.push(frame);

    client_stream_type s(sock, role::client);
    message<flat_buffer> m;

    int calls = 0;
    lcy::system::error_code got_ec;
    std::size_t got_n = 0;

    s.async_read(m, [&](lcy::system::error_code ec, std::size_t n) {
        ++calls;
        got_ec = ec;
        got_n = n;
    });

    expect_size(calls, 1, "callback once");
    expect_true(!got_ec, "ec success");
    expect_size(got_n, frame.size(), "parsed bytes");
    expect_str(buf_str(m.body_container()), "hi", "body");

    std::cout << "  ok\n";
}

static void test_async_read_with_ping_auto_pong()
{
    std::cout << "[async read with ping auto pong]\n";

    mock_socket sock;
    sock.push(masked_frame(true, opcode::ping, "p", 0x01020304)
        + masked_frame(true, opcode::text, "hi", 0x05060708));

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;

    int calls = 0;
    lcy::system::error_code got_ec;

    s.async_read(m, [&](lcy::system::error_code ec, std::size_t) {
        ++calls;
        got_ec = ec;
    });

    expect_size(calls, 1, "callback once");
    expect_true(!got_ec, "ec success");
    expect_str(buf_str(m.body_container()), "hi", "body");
    expect_str(sock.written(),
        unmasked_frame(true, opcode::pong, "p"), "pong");

    std::cout << "  ok\n";
}

static void test_async_read_close_auto_echo()
{
    std::cout << "[async read close auto echo]\n";

    mock_socket sock;
    sock.push(masked_frame(true, opcode::close,
        close_payload(1000, "bye"), 0x01020304));

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;

    int calls = 0;
    lcy::system::error_code got_ec;

    s.async_read(m, [&](lcy::system::error_code ec, std::size_t) {
        ++calls;
        got_ec = ec;
    });

    expect_size(calls, 1, "callback once");
    expect_ec(got_ec, lcy::bytra::websocket::error::closed, "closed");
    expect_true(s.get_close_code() == close_code::normal_closure, "code");
    expect_str(sock.written(),
        unmasked_frame(true, opcode::close, close_payload(1000, "")),
        "close echo");

    std::cout << "  ok\n";
}

static void test_async_read_control_handler()
{
    std::cout << "[async read control handler]\n";

    mock_socket sock;
    sock.push(masked_frame(true, opcode::ping, "p", 0x01020304)
        + masked_frame(true, opcode::text, "hi", 0x05060708));

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;

    int pings = 0;
    int calls = 0;
    lcy::system::error_code got_ec;

    s.async_read(m,
        [&](const control_frame& frame) {
            if ( frame.get_opcode() == opcode::ping ) {
                ++pings;
            }
        },
        [&](lcy::system::error_code ec, std::size_t) {
            ++calls;
            got_ec = ec;
        });

    expect_size(calls, 1, "callback once");
    expect_size(pings, 1, "one ping");
    expect_true(!got_ec, "ec success");
    expect_str(buf_str(m.body_container()), "hi", "body");

    std::cout << "  ok\n";
}

static void test_async_read_ping_disabled()
{
    std::cout << "[async read ping disabled]\n";

    mock_socket sock;
    sock.push(masked_frame(true, opcode::ping, "p", 0x01020304)
        + masked_frame(true, opcode::text, "hi", 0x05060708));

    server_stream_type s(sock, role::server);
    s.set_auto_pong(false);

    message<flat_buffer> m;

    int calls = 0;
    lcy::system::error_code got_ec;

    s.async_read(m, [&](lcy::system::error_code ec, std::size_t) {
        ++calls;
        got_ec = ec;
    });

    expect_size(calls, 1, "callback once");
    expect_true(!got_ec, "ec success");
    expect_str(sock.written(), "", "no pong");

    std::cout << "  ok\n";
}

static void test_async_read_close_disabled_handler_echo()
{
    std::cout << "[async read close disabled handler echo]\n";

    mock_socket sock;
    sock.push(masked_frame(true, opcode::close,
        close_payload(1000, ""), 0x01020304));

    server_stream_type s(sock, role::server);
    s.set_auto_close(false);

    message<flat_buffer> m;

    int calls = 0;
    lcy::system::error_code got_ec;
    int close_calls = 0;
    lcy::system::error_code close_ec;

    s.async_read(m,
        [&](const control_frame& frame) {
            if ( frame.get_opcode() == opcode::close ) {
                s.async_close(
                    [&](lcy::system::error_code ec, std::size_t) {
                        ++close_calls;
                        close_ec = ec;
                    });
            }
        },
        [&](lcy::system::error_code ec, std::size_t) {
            ++calls;
            got_ec = ec;
        });

    expect_size(calls, 1, "read callback once");
    expect_ec(got_ec, lcy::bytra::websocket::error::closed, "closed");
    expect_size(close_calls, 1, "close callback once");
    expect_true(!close_ec, "async close success");
    expect_str(sock.written(),
        unmasked_frame(true, opcode::close, close_payload(1000, "")),
        "manual echo");

    std::cout << "  ok\n";
}

static void test_async_close_after_closed_rejected()
{
    std::cout << "[async close after closed rejected]\n";

    mock_socket sock;
    sock.push(masked_frame(true, opcode::close,
        close_payload(1000, ""), 0x01020304));

    server_stream_type s(sock, role::server);
    s.set_auto_close(false);

    message<flat_buffer> m;

    int calls = 0;
    lcy::system::error_code got_ec;

    s.async_read(m, [&](lcy::system::error_code ec, std::size_t) {
        ++calls;
        got_ec = ec;
    });

    expect_size(calls, 1, "read callback once");
    expect_ec(got_ec, lcy::bytra::websocket::error::closed, "closed");
    expect_str(sock.written(), "", "no echo");

    int close_calls = 0;
    lcy::system::error_code close_ec;

    s.async_close([&](lcy::system::error_code ec, std::size_t) {
        ++close_calls;
        close_ec = ec;
    });

    expect_size(close_calls, 1, "close callback once");
    expect_ec(close_ec, lcy::bytra::websocket::error::invalid_state, "invalid_state");

    std::cout << "  ok\n";
}

static void test_async_close_failure_rolls_back()
{
    std::cout << "[async close failure rolls back]\n";

    mock_socket sock;
    server_stream_type s(sock, role::server);

    sock.set_write_error(
        detail::make_websocket_error_code(
            lcy::bytra::websocket::error::invalid_frame));

    int calls = 0;
    lcy::system::error_code got_ec;

    s.async_close([&](lcy::system::error_code ec, std::size_t) {
        ++calls;
        got_ec = ec;
    });

    expect_size(calls, 1, "first callback once");
    expect_ec(got_ec, lcy::bytra::websocket::error::invalid_frame, "write error");

    sock.clear_write_error();

    calls = 0;
    got_ec = lcy::system::error_code();

    s.async_close([&](lcy::system::error_code ec, std::size_t) {
        ++calls;
        got_ec = ec;
    });

    expect_size(calls, 1, "retry callback once");
    expect_true(!got_ec, "retry succeeds");
    expect_str(sock.written(),
        unmasked_frame(true, opcode::close, close_payload(1000, "")),
        "close frame after retry");

    std::cout << "  ok\n";
}

static void test_async_write_masks()
{
    std::cout << "[async write masks]\n";

    mock_socket sock;
    client_stream_type s(sock, role::client);
    s.set_mask_generator(fixed_mask_generator(0x01020304));

    message<flat_buffer> m(opcode::text);
    set_body(m, "Hi");

    int calls = 0;
    std::size_t got_n = 0;
    lcy::system::error_code got_ec;

    s.async_write(m, [&](lcy::system::error_code ec, std::size_t n) {
        ++calls;
        got_ec = ec;
        got_n = n;
    });

    expect_size(calls, 1, "callback once");
    expect_true(!got_ec, "ec success");
    expect_size(got_n, 8, "bytes written");

    std::string expected;
    expected.push_back(static_cast<char>(0x81));
    expected.push_back(static_cast<char>(0x82));
    expected.push_back(0x01);
    expected.push_back(0x02);
    expected.push_back(0x03);
    expected.push_back(0x04);
    expected.push_back(static_cast<char>(0x48 ^ 0x01));
    expected.push_back(static_cast<char>(0x69 ^ 0x02));

    expect_str(sock.written(), expected, "masked frame");

    std::cout << "  ok\n";
}

static void test_async_write_control()
{
    std::cout << "[async write control]\n";

    mock_socket sock;
    server_stream_type s(sock, role::server);

    int calls = 0;
    lcy::system::error_code got_ec;

    control_frame ping;
    make_ping("p", ping);
    s.async_write_control(ping,
        [&](lcy::system::error_code ec, std::size_t) {
            ++calls;
            got_ec = ec;
        });

    expect_size(calls, 1, "callback once");
    expect_true(!got_ec, "ec success");
    expect_str(sock.written(),
        unmasked_frame(true, opcode::ping, "p"), "ping frame");

    std::cout << "  ok\n";
}

static void test_async_close()
{
    std::cout << "[async close]\n";

    mock_socket sock;
    server_stream_type s(sock, role::server);

    int calls = 0;
    lcy::system::error_code got_ec;

    s.async_close(close_code::normal_closure, "",
        [&](lcy::system::error_code ec, std::size_t) {
            ++calls;
            got_ec = ec;
        });

    expect_size(calls, 1, "callback once");
    expect_true(!got_ec, "ec success");
    expect_str(sock.written(),
        unmasked_frame(true, opcode::close, close_payload(1000, "")),
        "close frame");

    message<flat_buffer> m;
    lcy::system::error_code ec;
    s.write(m, ec);
    expect_ec(ec, lcy::bytra::websocket::error::invalid_state, "write after close");

    std::cout << "  ok\n";
}

static void test_async_read_socket_error()
{
    std::cout << "[async read socket error]\n";

    mock_socket sock;
    sock.set_read_error(
        detail::make_websocket_error_code(
            lcy::bytra::websocket::error::invalid_frame));

    server_stream_type s(sock, role::server);
    message<flat_buffer> m;

    int calls = 0;
    lcy::system::error_code got_ec;

    s.async_read(m, [&](lcy::system::error_code ec, std::size_t) {
        ++calls;
        got_ec = ec;
    });

    expect_size(calls, 1, "callback once");
    expect_ec(got_ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_async_write_socket_error()
{
    std::cout << "[async write socket error]\n";

    mock_socket sock;
    sock.set_write_error(
        detail::make_websocket_error_code(
            lcy::bytra::websocket::error::invalid_frame));

    server_stream_type s(sock, role::server);

    message<flat_buffer> m(opcode::text);
    set_body(m, "hi");

    int calls = 0;
    lcy::system::error_code got_ec;

    s.async_write(m, [&](lcy::system::error_code ec, std::size_t) {
        ++calls;
        got_ec = ec;
    });

    expect_size(calls, 1, "callback once");
    expect_ec(got_ec, lcy::bytra::websocket::error::invalid_frame, "invalid_frame");

    std::cout << "  ok\n";
}

static void test_handshake_and_echo_composition()
{
    std::cout << "[handshake and echo composition]\n";

    mock_socket client_sock;
    mock_socket server_sock;
    lcy::system::error_code ec;

    http::request<flat_buffer> request;
    make_upgrade_request(request, "/chat", "example.com",
        protocols_t{ "chat" }, "dGhlIHNhbXBsZSBub25jZQ==", ec);
    expect_true(!ec, "request built");

    server_sock.push(request.header_to_string());

    http::request_parser<flat_buffer> request_parser;
    http::request<flat_buffer> parsed_request;
    flat_buffer server_http_buffer;

    {
        auto view = server_http_buffer.prepare(4096);
        std::size_t n = server_sock.read_some(view, ec);
        server_http_buffer.commit(n);

        std::size_t consumed = request_parser.parse(
            static_cast<const char*>(server_http_buffer.data()),
            server_http_buffer.size(), parsed_request, ec);
        server_http_buffer.consume(consumed);
    }

    expect_true(!ec, "request parsed");
    expect_true(is_upgrade_request(parsed_request, ec), "upgrade valid");
    expect_true(!ec, "upgrade ec success");

    http::response<flat_buffer> response;
    std::string selected;
    make_upgrade_response(parsed_request, response,
        protocols_t{ "chat" }, selected, ec);
    expect_true(!ec, "response built");
    expect_str(selected, "chat", "selected subprotocol");

    client_sock.push(response.header_to_string());

    http::response_parser<flat_buffer> response_parser;
    http::response<flat_buffer> parsed_response;
    flat_buffer client_http_buffer;

    {
        auto view = client_http_buffer.prepare(4096);
        std::size_t n = client_sock.read_some(view, ec);
        client_http_buffer.commit(n);

        std::size_t consumed = response_parser.parse(
            static_cast<const char*>(client_http_buffer.data()),
            client_http_buffer.size(), parsed_response, ec);
        client_http_buffer.consume(consumed);
    }

    expect_true(!ec, "response parsed");

    std::string verified;
    verify_upgrade_response(request, parsed_response, verified, ec);
    expect_true(!ec, "response verified");
    expect_str(verified, "chat", "verified subprotocol");

    client_stream_type client(client_sock, role::client);
    client.set_mask_generator(fixed_mask_generator(0x01020304));
    server_stream_type server(server_sock, role::server);

    message<flat_buffer> outgoing(opcode::text);
    set_body(outgoing, "hello");

    client.write(outgoing, ec);
    expect_true(!ec, "client write");

    server_sock.push(client_sock.written());
    client_sock.clear_written();

    message<flat_buffer> incoming;
    server.read(incoming, ec);
    expect_true(!ec, "server read");
    expect_str(buf_str(incoming.body_container()), "hello", "server body");

    message<flat_buffer> reply(opcode::binary);
    set_body(reply, std::string("\x00\x01\x02", 3));

    server.write(reply, ec);
    expect_true(!ec, "server write");

    client_sock.push(server_sock.written());
    server_sock.clear_written();

    message<flat_buffer> reply_in;
    client.read(reply_in, ec);
    expect_true(!ec, "client read");
    expect_true(reply_in.get_opcode() == opcode::binary, "binary");
    expect_size(reply_in.body_container().size(), 3, "binary body");

    client.close(close_code::normal_closure, "", ec);
    expect_true(!ec, "client close");

    server_sock.push(client_sock.written());
    client_sock.clear_written();

    message<flat_buffer> close_in;
    server.read(close_in, ec);
    expect_ec(ec, lcy::bytra::websocket::error::closed, "server closed");

    client_sock.push(server_sock.written());
    server_sock.clear_written();

    message<flat_buffer> peer_close;
    client.read(peer_close, ec);
    expect_ec(ec, lcy::bytra::websocket::error::closed, "client closed");

    std::cout << "  ok\n";
}

int main()
{
    test_server_reads_masked_text();
    test_client_reads_unmasked_text();
    test_client_write_masks_payload();
    test_server_write_does_not_mask();
    test_auto_pong();
    test_auto_pong_disabled();
    test_client_auto_pong_is_masked();
    test_auto_close();
    test_auto_close_disabled_handler_echo();
    test_close_after_closed_without_echo_rejected();
    test_control_handler();
    test_initiated_close_and_peer_close();
    test_close_is_idempotent();
    test_leftover_buffered_frames();
    test_frame_limit();
    test_stream_message_limit();
    test_write_invalid_utf8_text_rejected();
    test_socket_error_propagates();
    test_read_after_close_invalid_state();
    test_throwing_overload();

    test_async_read_text();
    test_async_read_with_ping_auto_pong();
    test_async_read_close_auto_echo();
    test_async_read_control_handler();
    test_async_read_ping_disabled();
    test_async_read_close_disabled_handler_echo();
    test_async_close_after_closed_rejected();
    test_async_write_masks();
    test_async_write_control();
    test_async_close();
    test_async_close_failure_rolls_back();
    test_async_read_socket_error();
    test_async_write_socket_error();

    test_handshake_and_echo_composition();

    std::cout << "\nall websocket stream tests passed\n";
    return 0;
}
