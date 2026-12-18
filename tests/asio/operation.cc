// test_operation.cc
#include <cassert>
#include <iostream>
#include <utility>
#include <vector>

#include "lcy/asio/detail/operation.hpp"

using namespace lcy::asio::detail;

static void test_default_operation()
{
    std::cout << "[test_default_operation]\n";

    operation op;
    assert(op.get_signum() == -1);
    assert(!op.get_errorc());
    assert(static_cast<int>(op.get_errorc()) == 0);
}

static void test_set_get()
{
    std::cout << "[test_set_get]\n";

    operation op([](lcy::system::error_code, int) {});
    lcy::system::error_code ec =
        lcy::asio::detail::make_asio_error_code(lcy::asio::error::eof);
    op.set_errorc(ec);
    op.set_signum(15);

    assert(op.get_errorc() == ec);
    assert(static_cast<int>(op.get_errorc()) == static_cast<int>(lcy::asio::error::eof));
    assert(op.get_signum() == 15);
}

static void test_invoke()
{
    std::cout << "[test_invoke]\n";

    lcy::system::error_code got_ec;
    int got_signum = 0;

    operation op([&](lcy::system::error_code ec, int signum) {
        got_ec = ec;
        got_signum = signum;
    });

    lcy::system::error_code ec =
        lcy::asio::detail::make_asio_error_code(lcy::asio::error::already_open);
    op.set_errorc(ec);
    op.set_signum(9);
    op();

    assert(got_ec == ec);
    assert(got_signum == 9);
}

static void test_move_and_store()
{
    std::cout << "[test_move_and_store]\n";

    int calls = 0;
    operation op([&](lcy::system::error_code, int) {
        ++calls;
    });
    op.set_signum(3);

    std::vector<operation> ops;
    ops.push_back(std::move(op));
    assert(ops.size() == 1);
    assert(ops.front().get_signum() == 3);

    ops.front()();
    assert(calls == 1);
}

int main()
{
    test_default_operation();
    test_set_get();
    test_invoke();
    test_move_and_store();

    std::cout << "operation tests passed\n";
    return 0;
}
