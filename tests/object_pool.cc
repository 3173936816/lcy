// test_object_pool.cc
#include <cassert>
#include <iostream>
#include <list>
#include <random>
#include <set>

#include "lcy/object_pool.hpp"

namespace {

struct counted_object
{
    static int alive;
    static int constructed;
    static int destroyed;

    explicit counted_object(int v) : value(v) {
        ++alive;
        ++constructed;
    }

    ~counted_object() {
        --alive;
        ++destroyed;
    }

    int value;
};

int counted_object::alive = 0;
int counted_object::constructed = 0;
int counted_object::destroyed = 0;

void reset_counters()
{
    counted_object::alive = 0;
    counted_object::constructed = 0;
    counted_object::destroyed = 0;
}

void test_basic_alloc_free()
{
    std::cout << "[test_basic_alloc_free]\n";
    reset_counters();

    {
        lcy::object_pool<counted_object> pool;

        counted_object* a = pool.alloc(10);
        counted_object* b = pool.alloc(20);
        assert(a && b && a != b);
        assert(a->value == 10);
        assert(b->value == 20);
        assert(counted_object::alive == 2);
        assert(counted_object::constructed == 2);

        pool.free(a);
        assert(counted_object::alive == 2);

        std::list<counted_object*> live;
        const lcy::object_pool<counted_object>& cpool = pool;
        cpool.get_live_objects(live);
        assert(live.size() == 1);
        assert(live.front() == b);

        // Freed objects are returned from the free list without reconstruction.
        counted_object* c = pool.alloc(30);
        assert(c == a);
        assert(c->value == 10);

        pool.free(b);
        pool.free(c);
    }

    assert(counted_object::alive == 0);
    assert(counted_object::constructed == 2);
    assert(counted_object::destroyed == 2);
}

void test_free_unknown_and_empty()
{
    std::cout << "[test_free_unknown_and_empty]\n";
    reset_counters();

    lcy::object_pool<counted_object> pool;

    counted_object stack_object(1);
    pool.free(&stack_object);

    counted_object* p = pool.alloc(2);
    assert(p->value == 2);
    pool.free(p);
    pool.free(p);

    std::list<counted_object*> live;
    pool.get_live_objects(live);
    assert(live.empty());
}

void test_random_stress()
{
    std::cout << "[test_random_stress]\n";
    reset_counters();

    std::mt19937 rng(20261218u);
    std::set<counted_object*> live_expected;
    std::set<counted_object*> all_seen;

    {
        lcy::object_pool<counted_object> pool;

        for ( int i = 0; i < 2000; ++i ) {
            int op = static_cast<int>(rng() % 100);
            if ( live_expected.empty() || op < 55 ) {
                counted_object* p = pool.alloc(i);
                assert(p != 0);
                assert(live_expected.insert(p).second);
                all_seen.insert(p);
            } else {
                auto it = live_expected.begin();
                std::advance(it, rng() % live_expected.size());
                counted_object* p = *it;
                live_expected.erase(it);
                pool.free(p);
            }
        }

        std::list<counted_object*> live;
        const lcy::object_pool<counted_object>& cpool = pool;
        cpool.get_live_objects(live);
        assert(live.size() == live_expected.size());
        for ( auto p : live ) {
            assert(live_expected.find(p) != live_expected.end());
        }

        // Return everything so the destructor can free them.
        for ( auto p : live_expected ) {
            pool.free(p);
        }
    }

    assert(counted_object::alive == 0);
    assert(counted_object::constructed == counted_object::destroyed);
    assert(counted_object::constructed
        <= static_cast<int>(all_seen.size()));
}

}   // namespace

int main()
{
    test_basic_alloc_free();
    test_free_unknown_and_empty();
    test_random_stress();

    std::cout << "object_pool tests passed\n";
    return 0;
}
