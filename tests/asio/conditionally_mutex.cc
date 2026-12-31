// test_conditionally_mutex.cc
#include <atomic>
#include <cassert>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

#include "lcy/asio/detail/conditionally_mutex.hpp"

using namespace lcy::asio::detail;

static void test_flags_and_mutex_fetch()
{
    std::cout << "[test_flags_and_mutex_fetch]\n";

    conditionally_mutex enabled;
    assert(enabled.enable_lock());
    assert(&enabled.get_mutex() == &enabled.get_mutex());
    const conditionally_mutex& cenabled = enabled;
    assert(cenabled.enable_lock());

    conditionally_mutex disabled(false);
    assert(!disabled.enable_lock());
    assert(&disabled.get_mutex() == &disabled.get_mutex());
}

static void test_lock_unlock()
{
    std::cout << "[test_lock_unlock]\n";

    conditionally_mutex m1(true);
    m1.lock();
    m1.unlock();

    conditionally_mutex m2(false);
    m2.lock();
    m2.unlock();

    // Locking via lock_guard must also work for both modes.
    {
        std::lock_guard<conditionally_mutex> lock(m1);
    }
    {
        std::lock_guard<conditionally_mutex> lock(m2);
    }
}

static void test_mutual_exclusion()
{
    std::cout << "[test_mutual_exclusion]\n";

    conditionally_mutex mutex(true);
    long long counter = 0;
    const long long per_thread = 20000;
    const int thread_count = 4;

    std::vector<std::thread> threads;
    for ( int i = 0; i < thread_count; ++i ) {
        threads.emplace_back([&]() {
            for ( long long j = 0; j < per_thread; ++j ) {
                std::lock_guard<conditionally_mutex> lock(mutex);
                long long tmp = counter;
                ++tmp;
                counter = tmp;
            }
        });
    }
    for ( auto& t : threads ) {
        t.join();
    }

    assert(counter == per_thread * thread_count);
}

static void test_disabled_no_lock()
{
    std::cout << "[test_disabled_no_lock]\n";

    conditionally_mutex mutex(false);
    std::atomic<int> entered(0);
    std::atomic<int> max_entered(0);

    std::vector<std::thread> threads;
    for ( int i = 0; i < 4; ++i ) {
        threads.emplace_back([&]() {
            for ( int j = 0; j < 1000; ++j ) {
                mutex.lock();
                int now = entered.fetch_add(1) + 1;
                int prev = max_entered.load();
                while ( prev < now
                        && !max_entered.compare_exchange_weak(prev, now) ) {
                }
                for ( volatile int k = 0; k < 100; ++k ) {
                }
                entered.fetch_sub(1);
                mutex.unlock();
            }
        });
    }
    for ( auto& t : threads ) {
        t.join();
    }

    assert(entered.load() == 0);
    assert(max_entered.load() >= 1);
}

int main()
{
    test_flags_and_mutex_fetch();
    test_lock_unlock();
    test_mutual_exclusion();
    test_disabled_no_lock();

    std::cout << "conditionally_mutex tests passed\n";
    return 0;
}
