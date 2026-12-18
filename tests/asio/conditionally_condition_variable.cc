// test_conditionally_condition_variable.cc
#include <atomic>
#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

#include "lcy/asio/detail/conditionally_condition_variable.hpp"

using namespace lcy::asio::detail;

static void test_no_waiters()
{
    std::cout << "[test_no_waiters]\n";

    conditionally_condition_variable cv;
    assert(!cv.notify_one());
    cv.notify_all();
    assert(!cv.notify_one());
}

static void test_notify_one()
{
    std::cout << "[test_notify_one]\n";

    conditionally_mutex mutex(true);
    conditionally_condition_variable cv;
    bool ready = false;
    bool done = false;
    std::atomic<bool> waiter_started(false);

    std::thread waiter([&]() {
        std::lock_guard<conditionally_mutex> lock(mutex);
        waiter_started.store(true);
        cv.wait(mutex, [&]() { return ready; });
        done = true;
    });

    // Wait until the waiter owns the mutex and is about to block; then
    // acquiring the mutex guarantees it has reached cond_.wait().
    while ( !waiter_started.load() ) {
        std::this_thread::yield();
    }
    {
        std::lock_guard<conditionally_mutex> lock(mutex);
        ready = true;
        assert(cv.notify_one());
    }
    waiter.join();

    assert(done);
    assert(!cv.notify_one());
}

static void test_notify_all()
{
    std::cout << "[test_notify_all]\n";

    conditionally_mutex mutex(true);
    conditionally_condition_variable cv;
    bool ready = false;
    const int count = 5;
    std::atomic<int> started(0);
    std::atomic<int> woke(0);

    std::vector<std::thread> waiters;
    for ( int i = 0; i < count; ++i ) {
        waiters.emplace_back([&]() {
            std::lock_guard<conditionally_mutex> lock(mutex);
            started.fetch_add(1);
            cv.wait(mutex, [&]() { return ready; });
            woke.fetch_add(1);
        });
    }

    while ( started.load() != count ) {
        std::this_thread::yield();
    }
    {
        std::lock_guard<conditionally_mutex> lock(mutex);
        ready = true;
        cv.notify_all();
    }
    for ( auto& t : waiters ) {
        t.join();
    }

    assert(woke.load() == count);
}

static void test_repeated_notify()
{
    std::cout << "[test_repeated_notify]\n";

    conditionally_mutex mutex(true);
    conditionally_condition_variable cv;

    for ( int round = 0; round < 50; ++round ) {
        bool ready = false;
        bool done = false;
        std::atomic<bool> started(false);

        std::thread waiter([&]() {
            std::lock_guard<conditionally_mutex> lock(mutex);
            started.store(true);
            cv.wait(mutex, [&]() { return ready; });
            done = true;
        });

        while ( !started.load() ) {
            std::this_thread::yield();
        }
        {
            std::lock_guard<conditionally_mutex> lock(mutex);
            ready = true;
            cv.notify_one();
        }
        waiter.join();
        assert(done);
    }
}

int main()
{
    test_no_waiters();
    test_notify_one();
    test_notify_all();
    test_repeated_notify();

    std::cout << "conditionally_condition_variable tests passed\n";
    return 0;
}
