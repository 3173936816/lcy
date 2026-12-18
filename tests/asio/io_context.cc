// test_io_context.cc
#include <atomic>
#include <cassert>
#include <iostream>
#include <random>
#include <thread>
#include <vector>

#include "lcy/asio/asio.hpp"
#include "lcy/asio/io_context.hpp"
#include "lcy/asio/strand.hpp"
#include "lcy/asio/work_guard.hpp"

using namespace lcy::asio;

static void test_concurrency_mode()
{
    std::cout << "[test_concurrency_mode]\n";

    io_context st(LCY_ASIO_CONCURRENCY_MODE_ST);
    assert(st.concurrency_mode() == LCY_ASIO_CONCURRENCY_MODE_ST);
    assert(st.concurrency_mode() == 0);

    io_context mt(LCY_ASIO_CONCURRENCY_MODE_MT);
    assert(mt.concurrency_mode() == LCY_ASIO_CONCURRENCY_MODE_MT);
    assert(mt.concurrency_mode() == 1);

    io_context def;
    assert(def.concurrency_mode() == LCY_ASIO_CONCURRENCY_MODE_MT);

    static_assert(LCY_ASIO_CONCURRENCY_MODE_ST == 0, "ST mode value");
    static_assert(LCY_ASIO_CONCURRENCY_MODE_MT == 1, "MT mode value");
}

static void test_post_and_run()
{
    std::cout << "[test_post_and_run]\n";

    io_context ioc;
    int order = 0;
    int sum = 0;

    for ( int i = 1; i <= 5; ++i ) {
        post(ioc, [&, i]() {
            order = order * 10 + i;
            sum += i;
        });
    }

    std::size_t executed = ioc.run();
    assert(executed == 5);
    assert(order == 12345);
    assert(sum == 15);

    // Nothing left: run() returns immediately.
    assert(ioc.run() == 0);
}

static void test_post_from_task()
{
    std::cout << "[test_post_from_task]\n";

    io_context ioc;
    int count = 0;

    post(ioc, [&]() {
        ++count;
        post(ioc, [&]() {
            ++count;
            post(ioc, [&]() {
                ++count;
            });
        });
    });

    std::size_t executed = ioc.run();
    assert(executed == 3);
    assert(count == 3);
}

static void test_stop_before_run()
{
    std::cout << "[test_stop_before_run]\n";

    io_context ioc;
    bool ran = false;
    post(ioc, [&]() {
        ran = true;
    });
    ioc.stop();

    assert(ioc.run() == 0);
    assert(!ran);

    // After stop, newly posted tasks are not executed by run().
    post(ioc, [&]() {
        ran = true;
    });
    assert(ioc.run() == 0);
    assert(!ran);
}

static void test_random_tasks()
{
    std::cout << "[test_random_tasks]\n";

    std::mt19937 rng(20261218u);
    std::uniform_int_distribution<int> count_dist(1, 300);
    std::uniform_int_distribution<int> value_dist(-1000, 1000);

    for ( int round = 0; round < 20; ++round ) {
        io_context ioc;
        int n = count_dist(rng);
        long long expected = 0;
        long long actual = 0;
        int seen = 0;

        for ( int i = 0; i < n; ++i ) {
            int value = value_dist(rng);
            expected += value;
            post(ioc, [&, value]() {
                actual += value;
                ++seen;
            });
        }

        std::size_t executed = ioc.run();
        assert(static_cast<int>(executed) == n);
        assert(seen == n);
        assert(actual == expected);
    }
}

static void test_multithread_post()
{
    std::cout << "[test_multithread_post]\n";

    io_context ioc(LCY_ASIO_CONCURRENCY_MODE_MT);
    work_guard guard(ioc);
    std::atomic<int> counter(0);
    const int producer_count = 4;
    const int per_producer = 2000;

    std::vector<std::thread> producers;
    for ( int i = 0; i < producer_count; ++i ) {
        producers.emplace_back([&]() {
            for ( int j = 0; j < per_producer; ++j ) {
                post(ioc, [&]() {
                    counter.fetch_add(1);
                });
            }
        });
    }

    std::vector<std::thread> runners;
    for ( int i = 0; i < 4; ++i ) {
        runners.emplace_back([&]() {
            ioc.run();
        });
    }

    for ( auto& t : producers ) {
        t.join();
    }
    guard.reset();
    for ( auto& t : runners ) {
        t.join();
    }

    assert(counter.load() == producer_count * per_producer);
}

int main()
{
    test_concurrency_mode();
    test_post_and_run();
    test_post_from_task();
    test_stop_before_run();
    test_random_tasks();
    test_multithread_post();

    std::cout << "io_context tests passed\n";
    return 0;
}
