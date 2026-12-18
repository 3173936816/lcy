// test_noncopyable.cc
#include <cassert>
#include <iostream>
#include <type_traits>

#include "lcy/noncopyable.hpp"

class derived_noncopyable :
    private lcy::noncopyable
{
public:
    derived_noncopyable() : value(42) {}

    int value;
};

static void test_noncopyable_traits()
{
    std::cout << "[test_noncopyable_traits]\n";

    static_assert(!std::is_copy_constructible<derived_noncopyable>::value,
        "derived_noncopyable should not be copy constructible");
    static_assert(!std::is_copy_assignable<derived_noncopyable>::value,
        "derived_noncopyable should not be copy assignable");
    static_assert(!std::is_copy_constructible<lcy::noncopyable>::value,
        "noncopyable should not be copy constructible");
    static_assert(!std::is_copy_assignable<lcy::noncopyable>::value,
        "noncopyable should not be copy assignable");

    derived_noncopyable obj;
    assert(obj.value == 42);
}

int main()
{
    test_noncopyable_traits();

    std::cout << "noncopyable tests passed\n";
    return 0;
}
