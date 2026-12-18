// test_version.cc
#include <cassert>
#include <iostream>

#include "lcy/version.hpp"

static void test_version_macros()
{
    std::cout << "[test_version_macros]\n";

    static_assert(LCY_VERSION / 100000 == 1, "major should be 1");
    static_assert((LCY_VERSION / 100) % 1000 == 0, "minor should be 0");
    static_assert(LCY_VERSION % 100 == 0, "sub-minor should be 0");

    assert(LCY_VERSION / 100000 == 1);
    assert((LCY_VERSION / 100) % 1000 == 0);
    assert(LCY_VERSION % 100 == 0);
}

int main()
{
    test_version_macros();

    std::cout << "version tests passed\n";
    return 0;
}
