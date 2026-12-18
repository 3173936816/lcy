// test_system_timer.cc
#include <atomic>
#include <cassert>
#include <chrono>
#include <iostream>
#include <random>
#include <thread>
#include <vector>

#include "lcy/asio/io_context.hpp"
#include "lcy/asio/system_timer.hpp"
#include "lcy/asio/work_guard.hpp"

using namespace lcy::asio;

static long long now_ms()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

static void test_basic()
{
    std::cout << "[test_basic]\n";

    io_context ioc(1);
    system_timer timer(ioc);
    bool fired = false;

    timer.expires_after(30);
    timer.async_wait([&](lcy::system::error_code ec) {
        assert(!ec);
        fired = true;
        ioc.stop();
    });

    long long t0 = now_ms();
    ioc.run();
    long long elapsed = now_ms() - t0;

    assert(fired);
    assert(elapsed >= 30);
}

static void test_expires_at()
{
    std::cout << "[test_expires_at]\n";

    io_context ioc(1);
    system_timer timer(ioc);
    bool fired = false;

    long long target = system_timer::clock::now() + 20;
    timer.expires_at(target);
    timer.async_wait([&](lcy::system::error_code ec) {
        assert(!ec);
        fired = true;
        ioc.stop();
    });

    ioc.run();
    assert(fired);
}

static void test_cancel_and_expiry()
{
    std::cout << "[test_cancel_and_expiry]\n";

    io_context ioc(1);
    system_timer timer(ioc);
    bool fired = false;

    timer.expires_after(200);
    assert(timer.expiry() > 0);
    timer.async_wait([&](lcy::system::error_code ec) {
        if ( !ec ) {
            fired = true;
        }
        ioc.stop();
    });

    timer.cancel();
    ioc.run();
    assert(!fired);
}

static void test_sync_wait()
{
    std::cout << "[test_sync_wait]\n";

    io_context ioc;
    system_timer timer(ioc);
    lcy::system::error_code ec;

    timer.expires_after(15);
    long long t0 = now_ms();
    timer.wait(ec);
    long long elapsed = now_ms() - t0;
    assert(!ec);
    assert(elapsed >= 15);

    timer.expires_after(10);
    timer.wait();
}

static void test_multiple_timers_random_order()
{
    std::cout << "[test_multiple_timers_random_order]\n";

    io_context ioc(1);
    std::mt19937 rng(303u);
    const int count = 8;
    std::vector<long long> delays;
    std::vector<system_timer*> timers;
    std::vector<int> fired;

    for ( int i = 0; i < count; ++i ) {
        delays.push_back(5 + (rng() % 30));
        timers.push_back(new system_timer(ioc));
    }

    int remaining = count;
    for ( int i = 0; i < count; ++i ) {
        timers[i]->expires_after(delays[i]);
        timers[i]->async_wait([&, i](lcy::system::error_code ec) {
            assert(!ec);
            fired.push_back(i);
            if ( --remaining == 0 ) {
                ioc.stop();
            }
        });
    }

    ioc.run();
    assert(remaining == 0);
    assert(static_cast<int>(fired.size()) == count);

    for ( auto timer : timers ) {
        delete timer;
    }
}

static void test_expiry_and_overwrite()
{
    std::cout << "[test_expiry_and_overwrite]\n";

    io_context ioc(1);
    system_timer timer(ioc);
    bool first_fired = false;
    bool second_fired = false;

    timer.expires_after(20);
    timer.async_wait([&](lcy::system::error_code ec) {
        if ( !ec ) {
            first_fired = true;
        }
    });

    timer.expires_after(5);
    timer.async_wait([&](lcy::system::error_code ec) {
        if ( !ec ) {
            second_fired = true;
        }
        ioc.stop();
    });

    ioc.run();
    assert(second_fired);
    (void)first_fired;
}

int main()
{
    test_basic();
    test_expires_at();
    test_cancel_and_expiry();
    test_sync_wait();
    test_multiple_timers_random_order();
    test_expiry_and_overwrite();

    std::cout << "system_timer tests passed\n";
    return 0;
}
