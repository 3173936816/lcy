// test_strand_service.cc
#include <algorithm>
#include <atomic>
#include <cassert>
#include <iostream>
#include <random>
#include <thread>
#include <vector>

#include "lcy/asio/detail/scheduler.hpp"
#include "lcy/asio/detail/strand_service.hpp"

using namespace lcy::asio::detail;

static void test_single_strand_order()
{
    std::cout << "[test_single_strand_order]\n";

    scheduler sch(1);
    strand_service service(sch);
    strand_service::strand_impl impl;
    service.construct(impl);

    std::vector<int> order;
    service.post(impl, [&]() {
        order.push_back(1);
        service.post(impl, [&]() {
            order.push_back(3);
        });
    });
    service.post(impl, [&]() {
        order.push_back(2);
    });

    sch.run();

    assert(order.size() == 3);
    assert(order[0] == 1);
    assert(order[1] == 2);
    assert(order[2] == 3);

    service.destroy(impl);
}

static void test_multiple_strands_random()
{
    std::cout << "[test_multiple_strands_random]\n";

    scheduler sch(1);
    strand_service service(sch);
    const int strand_count = 5;
    const int tasks_per_strand = 100;

    std::vector<strand_service::strand_impl*> impls;
    for ( int i = 0; i < strand_count; ++i ) {
        strand_service::strand_impl* impl =
            new strand_service::strand_impl;
        service.construct(*impl);
        impls.push_back(impl);
    }

    std::vector<std::vector<int> > seen(strand_count);
    std::vector<int> next_seq(strand_count, 0);
    std::mt19937 rng(808u);

    const int total_tasks = strand_count * tasks_per_strand;
    for ( int n = 0; n < total_tasks; ++n ) {
        int strand_id = static_cast<int>(rng() % strand_count);
        int seq = next_seq[strand_id]++;
        service.post(*impls[strand_id], [&, strand_id, seq]() {
            seen[strand_id].push_back(seq);
        });
    }

    sch.run();

    int total_seen = 0;
    for ( int i = 0; i < strand_count; ++i ) {
        assert(static_cast<int>(seen[i].size()) == next_seq[i]);
        for ( int j = 0; j < next_seq[i]; ++j ) {
            assert(seen[i][j] == j);
        }
        total_seen += static_cast<int>(seen[i].size());
    }
    assert(total_seen == total_tasks);

    for ( auto impl : impls ) {
        service.destroy(*impl);
        delete impl;
    }
}

static void test_multithread_strands()
{
    std::cout << "[test_multithread_strands]\n";

    scheduler sch(1);
    strand_service service(sch);
    const int strand_count = 4;
    const int tasks_per_strand = 500;

    std::vector<strand_service::strand_impl*> impls;
    for ( int i = 0; i < strand_count; ++i ) {
        strand_service::strand_impl* impl =
            new strand_service::strand_impl;
        service.construct(*impl);
        impls.push_back(impl);
    }

    std::vector<std::vector<int> > seen(strand_count);
    std::atomic<int> running(0);
    for ( int i = 0; i < strand_count; ++i ) {
        for ( int j = 0; j < tasks_per_strand; ++j ) {
            service.post(*impls[i], [&, i, j]() {
                seen[i].push_back(j);
                running.fetch_add(1);
            });
        }
    }

    std::vector<std::thread> threads;
    for ( int i = 0; i < 4; ++i ) {
        threads.emplace_back([&]() {
            sch.run();
        });
    }
    for ( auto& t : threads ) {
        t.join();
    }

    assert(running.load() == strand_count * tasks_per_strand);
    for ( int i = 0; i < strand_count; ++i ) {
        assert(static_cast<int>(seen[i].size()) == tasks_per_strand);
        for ( int j = 0; j < tasks_per_strand; ++j ) {
            assert(seen[i][j] == j);
        }
    }

    for ( auto impl : impls ) {
        service.destroy(*impl);
        delete impl;
    }
}

static void test_cleanup_clears_queue()
{
    std::cout << "[test_cleanup_clears_queue]\n";

    {
        scheduler sch(1);
        strand_service service(sch);
        strand_service::strand_impl impl;
        service.construct(impl);

        int count = 0;
        for ( int i = 0; i < 5; ++i ) {
            service.post(impl, [&]() {
                ++count;
            });
        }

        service.cleanup();
        sch.run();
        assert(count == 0);

        service.destroy(impl);
    }

    // A fresh strand works after a cleanup run.
    {
        scheduler sch(1);
        strand_service service(sch);
        strand_service::strand_impl impl;
        service.construct(impl);

        int count = 0;
        service.post(impl, [&]() {
            ++count;
        });
        sch.run();
        assert(count == 1);

        service.destroy(impl);
    }
}

static void test_cleanup_with_no_strands()
{
    std::cout << "[test_cleanup_with_no_strands]\n";

    scheduler sch(1);
    strand_service service(sch);
    service.cleanup();

    strand_service::strand_impl impl;
    service.construct(impl);
    int called = 0;
    service.post(impl, [&]() { ++called; });
    sch.run();
    assert(called == 1);
    service.destroy(impl);
}

int main()
{
    test_single_strand_order();
    test_multiple_strands_random();
    test_multithread_strands();
    test_cleanup_clears_queue();
    test_cleanup_with_no_strands();

    std::cout << "strand_service tests passed\n";
    return 0;
}
