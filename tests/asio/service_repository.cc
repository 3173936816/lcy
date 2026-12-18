// test_service_repository.cc
#include <atomic>
#include <cassert>
#include <iostream>
#include <thread>
#include <vector>

#include "lcy/asio/io_context.hpp"
#include "lcy/asio/detail/scheduler.hpp"
#include "lcy/asio/detail/service_repository.hpp"
#include "lcy/asio/detail/scheduler.hpp"

using namespace lcy::asio;
using namespace lcy::asio::detail;

namespace {

int g_service1_alive = 0;
int g_service1_cleanups = 0;
int g_service2_alive = 0;
int g_service2_cleanups = 0;

class test_service1 :
    public service_registry_base<test_service1>
{
public:
    explicit test_service1(scheduler& sch) : value_(0), sch_(&sch) {
        ++g_service1_alive;
    }

    ~test_service1() {
        --g_service1_alive;
    }

    void cleanup() override {
        ++g_service1_cleanups;
    }

    int value() const { return value_; }
    void set_value(int v) { value_ = v; }
    scheduler* get_scheduler() const { return sch_; }

private:
    int value_;
    scheduler* sch_;
};

class test_service2 :
    public service_registry_base<test_service2>
{
public:
    explicit test_service2(scheduler& sch) : sch_(&sch) {
        ++g_service2_alive;
    }

    ~test_service2() {
        --g_service2_alive;
    }

    void cleanup() override {
        ++g_service2_cleanups;
    }

private:
    scheduler* sch_;
};

void reset_counters()
{
    g_service1_alive = 0;
    g_service1_cleanups = 0;
    g_service2_alive = 0;
    g_service2_cleanups = 0;
}

void test_single_instance_per_type()
{
    std::cout << "[test_single_instance_per_type]\n";
    reset_counters();

    scheduler sch(1);
    {
        service_repository repo(1);

        test_service1& s1 = repo.use_service<test_service1>(sch);
        test_service1& s1_again = repo.use_service<test_service1>(sch);
        test_service2& s2 = repo.use_service<test_service2>(sch);

        assert(&s1 == &s1_again);
        assert(g_service1_alive == 1);
        assert(g_service2_alive == 1);
        assert(reinterpret_cast<void*>(&s1)
            != reinterpret_cast<void*>(&s2));
        assert(s1.get_scheduler() == &sch);

        s1.set_value(42);
        assert(repo.use_service<test_service1>(sch).value() == 42);

        assert(g_service1_cleanups == 0);
        assert(g_service2_cleanups == 0);
        repo.cleanup_services();
        assert(g_service1_cleanups == 1);
        assert(g_service2_cleanups == 1);
    }
    assert(g_service1_alive == 0);
    assert(g_service2_alive == 0);
}

void test_io_context_use_service()
{
    std::cout << "[test_io_context_use_service]\n";
    reset_counters();

    {
        io_context ioc;
        test_service1& s1 = use_service<test_service1>(ioc);
        test_service1& s1_again = use_service<test_service1>(ioc);
        assert(&s1 == &s1_again);
        assert(g_service1_alive == 1);

        s1.set_value(7);
        assert(use_service<test_service1>(ioc).value() == 7);
    }
    assert(g_service1_alive == 0);
    assert(g_service1_cleanups == 1);
}

void test_concurrent_use_service()
{
    std::cout << "[test_concurrent_use_service]\n";
    reset_counters();

    scheduler sch(1);
    {
        service_repository repo(1);
        const int thread_count = 8;
        test_service1* results[thread_count];
        for ( int i = 0; i < thread_count; ++i ) {
            results[i] = 0;
        }

        std::vector<std::thread> threads;
        for ( int i = 0; i < thread_count; ++i ) {
            threads.emplace_back([&, i]() {
                results[i] = &repo.use_service<test_service1>(sch);
            });
        }
        for ( auto& t : threads ) {
            t.join();
        }

        for ( int i = 0; i < thread_count; ++i ) {
            assert(results[i] == results[0]);
        }
        assert(g_service1_alive == 1);
    }
    assert(g_service1_alive == 0);
}

void test_cleanup_order_and_empty()
{
    std::cout << "[test_cleanup_order_and_empty]\n";
    reset_counters();

    scheduler sch(1);
    {
        service_repository repo(1);
        repo.cleanup_services();
        assert(g_service1_cleanups == 0);
        assert(g_service2_cleanups == 0);

        repo.use_service<test_service1>(sch);
        repo.use_service<test_service2>(sch);
        repo.cleanup_services();
        assert(g_service1_cleanups == 1);
        assert(g_service2_cleanups == 1);

        // cleanup may be called again; services stay alive.
        repo.cleanup_services();
        assert(g_service1_cleanups == 2);
        assert(g_service2_cleanups == 2);
    }
    assert(g_service1_alive == 0);
    assert(g_service2_alive == 0);
}

}   // namespace

int main()
{
    test_single_instance_per_type();
    test_io_context_use_service();
    test_concurrent_use_service();
    test_cleanup_order_and_empty();

    std::cout << "service_repository tests passed\n";
    return 0;
}
