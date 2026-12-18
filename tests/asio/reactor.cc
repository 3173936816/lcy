// test_reactor.cc
#include <cassert>
#include <cerrno>
#include <iostream>
#include <sys/socket.h>
#include <unistd.h>

#include "lcy/asio/detail/scheduler.hpp"
#include "lcy/asio/detail/reactor.hpp"
#include "lcy/asio/error.hpp"

using namespace lcy::asio::detail;

static void test_reactor_init()
{
    std::cout << "[test_reactor_init]\n";

    scheduler sch(1);
    reactor& r1 = sch.get_reactor();
    reactor& r2 = sch.get_reactor();
    assert(&r1 == &r2);
}

static void test_descriptor_state_lifecycle()
{
    std::cout << "[test_descriptor_state_lifecycle]\n";

    scheduler sch(1);
    reactor& r = sch.get_reactor();

    reactor::internal_descriptor_state* ds =
        r.alloc_internal_descriptor_state();
    assert(ds != 0);
    assert(ds->events_ == reactor::event_type::null);

    int fds[2];
    assert(::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == 0);

    assert(r.register_internal_descriptor_state(fds[0], ds) == 0);
    r.remove_internal_descriptor_state(fds[0], ds);

    // Registering a bad descriptor must fail with EBADF.
    assert(r.register_internal_descriptor_state(-1, ds) == EBADF);

    r.free_internal_descriptor_state(ds);
    ::close(fds[0]);
    ::close(fds[1]);
}

static void test_start_op_and_event()
{
    std::cout << "[test_start_op_and_event]\n";

    scheduler sch(1);
    reactor& r = sch.get_reactor();
    reactor::internal_descriptor_state* ds =
        r.alloc_internal_descriptor_state();

    int fds[2];
    assert(::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == 0);
    assert(r.register_internal_descriptor_state(fds[0], ds) == 0);

    bool called = false;
    lcy::system::error_code got_ec;
    r.start_op(fds[0], ds, reactor::event_type::read,
        operation([&](lcy::system::error_code ec, int) {
            got_ec = ec;
            called = true;
        }), false);

    const char byte = 'x';
    assert(::write(fds[1], &byte, 1) == 1);

    sch.run();
    assert(called);
    assert(!got_ec);

    char received = 0;
    assert(::recv(fds[0], &received, 1, 0) == 1);
    assert(received == 'x');

    r.remove_internal_descriptor_state(fds[0], ds);
    r.free_internal_descriptor_state(ds);
    ::close(fds[0]);
    ::close(fds[1]);
}

static void test_start_op_speculative()
{
    std::cout << "[test_start_op_speculative]\n";

    scheduler sch(1);
    reactor& r = sch.get_reactor();
    reactor::internal_descriptor_state* ds =
        r.alloc_internal_descriptor_state();

    int fds[2];
    assert(::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == 0);
    assert(r.register_internal_descriptor_state(fds[0], ds) == 0);

    const char bytes[] = "ready";
    assert(::write(fds[1], bytes, sizeof(bytes) - 1) == 5);

    bool called = false;
    lcy::system::error_code got_ec;
    r.start_op(fds[0], ds, reactor::event_type::read,
        operation([&](lcy::system::error_code ec, int) {
            got_ec = ec;
            called = true;
        }), true);

    sch.run();
    assert(called);
    assert(!got_ec);

    r.remove_internal_descriptor_state(fds[0], ds);
    r.free_internal_descriptor_state(ds);
    ::close(fds[0]);
    ::close(fds[1]);
}

static void test_cancel_ops()
{
    std::cout << "[test_cancel_ops]\n";

    scheduler sch(1);
    reactor& r = sch.get_reactor();
    reactor::internal_descriptor_state* ds =
        r.alloc_internal_descriptor_state();

    int fds[2];
    assert(::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == 0);
    assert(r.register_internal_descriptor_state(fds[0], ds) == 0);

    bool called = false;
    lcy::system::error_code got_ec;
    r.start_op(fds[0], ds, reactor::event_type::read,
        operation([&](lcy::system::error_code ec, int) {
            got_ec = ec;
            called = true;
        }), false);

    r.cancel_ops(fds[0], ds,
        reactor::event_type::read | reactor::event_type::write);

    sch.run();
    assert(called);
    assert(got_ec == lcy::asio::detail::make_asio_error_code(
        lcy::asio::error::operation_abort));

    // Cancelling when no op is pending must be harmless.
    r.cancel_ops(fds[0], ds,
        reactor::event_type::read | reactor::event_type::write);
    assert(sch.run() == 0);

    r.remove_internal_descriptor_state(fds[0], ds);
    r.free_internal_descriptor_state(ds);
    ::close(fds[0]);
    ::close(fds[1]);
}

int main()
{
    test_reactor_init();
    test_descriptor_state_lifecycle();
    test_start_op_and_event();
    test_start_op_speculative();
    test_cancel_ops();

    std::cout << "reactor tests passed\n";
    return 0;
}
