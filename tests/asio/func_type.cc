// test_func_type.cc
#include <cassert>
#include <cstddef>
#include <functional>
#include <iostream>

struct error_code
{
    explicit error_code(int a) : value(a) {}

    int value;
    operator bool() const { return value != 0; }
};

typedef std::function<void(error_code, std::size_t)> read_func_type;

static void test_callback_signatures()
{
    std::cout << "[test_callback_signatures]\n";

    int value_seen = 0;
    std::size_t n_seen = 0;

    read_func_type by_const_ref = [&](const error_code& ec,
        std::size_t n) {
        value_seen = ec.value;
        n_seen = n;
    };
    by_const_ref(error_code(42), 7);
    assert(value_seen == 42);
    assert(n_seen == 7);

    read_func_type by_value = [&](error_code ec, std::size_t n) {
        value_seen = ec.value;
        n_seen = n;
    };
    by_value(error_code(0), 11);
    assert(value_seen == 0);
    assert(n_seen == 11);

    static int static_seen = 0;
    static_seen = 0;
    read_func_type by_function_ptr =
        [](error_code ec, std::size_t n) {
            static_seen = ec.value + static_cast<int>(n);
        };
    by_function_ptr(error_code(5), 3);
    assert(static_seen == 8);
}

int main()
{
    test_callback_signatures();

    std::cout << "func_type tests passed\n";
    return 0;
}
