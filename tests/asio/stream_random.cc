// test_stream_random.cc
#include <algorithm>
#include <cassert>
#include <cstring>
#include <iostream>
#include <random>
#include <string>

#include "lcy/asio/buffer_view.hpp"
#include "lcy/asio/stream_read.hpp"
#include "lcy/asio/stream_write.hpp"
#include "lcy/asio/error.hpp"

namespace {

class random_transfer_socket
{
public:
    random_transfer_socket(const std::string& source, unsigned seed) :
        source_(source), source_pos_(0), written_(),
        rng_(seed), read_calls_(0), write_calls_(0) {}

    std::size_t read_some(lcy::asio::mutable_buffer_view view,
        lcy::system::error_code& ec)
    {
        ++read_calls_;
        if ( view.length() == 0 ) {
            ec = lcy::system::error_code();
            return 0;
        }
        if ( source_pos_ >= source_.size() ) {
            ec = lcy::asio::detail::make_asio_error_code(
                lcy::asio::error::eof);
            return 0;
        }
        std::size_t remain = source_.size() - source_pos_;
        std::size_t limit = std::min(view.length(), remain);
        std::size_t take = 1 + (rng_() % limit);
        std::memcpy(view.data(), source_.data() + source_pos_, take);
        source_pos_ += take;
        ec = lcy::system::error_code();
        return take;
    }

    template <typename Function>
    void async_read_some(lcy::asio::mutable_buffer_view view,
        Function func)
    {
        lcy::system::error_code ec;
        std::size_t n = read_some(view, ec);
        func(ec, n);
    }

    std::size_t write_some(lcy::asio::const_buffer_view view,
        lcy::system::error_code& ec)
    {
        ++write_calls_;
        if ( view.length() == 0 ) {
            ec = lcy::system::error_code();
            return 0;
        }
        std::size_t take = 1 + (rng_() % std::min<std::size_t>(
            view.length(), 23));
        written_.append(static_cast<const char*>(view.data()), take);
        ec = lcy::system::error_code();
        return take;
    }

    template <typename Function>
    void async_write_some(lcy::asio::const_buffer_view view,
        Function func)
    {
        lcy::system::error_code ec;
        std::size_t n = write_some(view, ec);
        func(ec, n);
    }

    const std::string& written() const { return written_; }
    int read_calls() const { return read_calls_; }
    int write_calls() const { return write_calls_; }

private:
    std::string source_;
    std::size_t source_pos_;
    std::string written_;
    std::mt19937 rng_;
    int read_calls_;
    int write_calls_;
};

std::string random_payload(std::mt19937& rng, std::size_t len)
{
    std::uniform_int_distribution<int> dist(0, 255);
    std::string data;
    data.reserve(len);
    for ( std::size_t i = 0; i < len; ++i ) {
        data.push_back(static_cast<char>(dist(rng)));
    }
    return data;
}

void test_sync_read_random_partial()
{
    std::cout << "[test_sync_read_random_partial]\n";

    std::mt19937 rng(11u);
    for ( int round = 0; round < 50; ++round ) {
        std::size_t len = 1 + (rng() % 500);
        std::string payload = random_payload(rng, len);

        random_transfer_socket socket(payload, static_cast<unsigned>(round));
        std::string out(payload.size(), '\0');
        lcy::system::error_code ec;

        std::size_t n = lcy::asio::read(socket,
            lcy::asio::mutable_buffer_view(&out[0], out.size()), ec);
        assert(!ec);
        assert(n == payload.size());
        assert(out == payload);
        assert(socket.read_calls() >= 1);
    }
}

void test_sync_write_random_partial()
{
    std::cout << "[test_sync_write_random_partial]\n";

    std::mt19937 rng(22u);
    for ( int round = 0; round < 50; ++round ) {
        std::size_t len = 1 + (rng() % 500);
        std::string payload = random_payload(rng, len);

        random_transfer_socket socket("", static_cast<unsigned>(round));
        lcy::system::error_code ec;

        std::size_t n = lcy::asio::write(socket,
            lcy::asio::const_buffer_view(payload.data(), payload.size()), ec);
        assert(!ec);
        assert(n == payload.size());
        assert(socket.written() == payload);
        assert(socket.write_calls() >= 1);
    }
}

void test_async_read_random_partial()
{
    std::cout << "[test_async_read_random_partial]\n";

    std::mt19937 rng(33u);
    for ( int round = 0; round < 30; ++round ) {
        std::size_t len = 1 + (rng() % 300);
        std::string payload = random_payload(rng, len);

        random_transfer_socket socket(payload, static_cast<unsigned>(round));
        std::string out(payload.size(), '\0');
        int callbacks = 0;
        lcy::system::error_code got_ec;
        std::size_t got_n = 0;

        lcy::asio::async_read(socket,
            lcy::asio::mutable_buffer_view(&out[0], out.size()),
            [&](lcy::system::error_code ec, std::size_t n) {
                ++callbacks;
                got_ec = ec;
                got_n = n;
            });

        assert(callbacks == 1);
        assert(!got_ec);
        assert(got_n == payload.size());
        assert(out == payload);
    }
}

void test_async_write_random_partial()
{
    std::cout << "[test_async_write_random_partial]\n";

    std::mt19937 rng(44u);
    for ( int round = 0; round < 30; ++round ) {
        std::size_t len = 1 + (rng() % 300);
        std::string payload = random_payload(rng, len);

        random_transfer_socket socket("", static_cast<unsigned>(round));
        int callbacks = 0;
        lcy::system::error_code got_ec;
        std::size_t got_n = 0;

        lcy::asio::async_write(socket,
            lcy::asio::const_buffer_view(payload.data(), payload.size()),
            [&](lcy::system::error_code ec, std::size_t n) {
                ++callbacks;
                got_ec = ec;
                got_n = n;
            });

        assert(callbacks == 1);
        assert(!got_ec);
        assert(got_n == payload.size());
        assert(socket.written() == payload);
    }
}

void test_read_eof_and_callbacks_once()
{
    std::cout << "[test_read_eof_and_callbacks_once]\n";

    random_transfer_socket socket("", 1u);
    char buf[8];
    lcy::system::error_code ec;
    std::size_t n = lcy::asio::read(socket,
        lcy::asio::mutable_buffer_view(buf, sizeof(buf)), ec);
    assert(n == 0);
    assert(ec == lcy::asio::detail::make_asio_error_code(
        lcy::asio::error::eof));

    int callbacks = 0;
    lcy::system::error_code got_ec;
    lcy::asio::async_read(socket,
        lcy::asio::mutable_buffer_view(buf, sizeof(buf)),
        [&](lcy::system::error_code e, std::size_t) {
            ++callbacks;
            got_ec = e;
        });
    assert(callbacks == 1);
    assert(got_ec == lcy::asio::detail::make_asio_error_code(
        lcy::asio::error::eof));
}

}   // namespace

int main()
{
    test_sync_read_random_partial();
    test_sync_write_random_partial();
    test_async_read_random_partial();
    test_async_write_random_partial();
    test_read_eof_and_callbacks_once();

    std::cout << "stream random transfer tests passed\n";
    return 0;
}
