// test_buffer_view.cc
#include <array>
#include <cassert>
#include <cstddef>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <type_traits>
#include <vector>

#include "lcy/asio/buffer_view.hpp"

using namespace lcy::asio;

static void test_const_buffer_view_basic()
{
    std::cout << "[test_const_buffer_view_basic]\n";

    const_buffer_view empty;
    assert(empty.data() == 0);
    assert(empty.length() == 0);
    assert(empty.size() == 0);

    const char data[] = "abcdef";
    const_buffer_view view(data, 6);
    assert(view.data() == data);
    assert(view.length() == 6);
    assert(view.size() == 6);

    const_buffer_view offset = view + 2;
    assert(offset.data() == data + 2);
    assert(offset.length() == 4);

    const_buffer_view clamped = view + 100;
    assert(clamped.data() == data + 6);
    assert(clamped.length() == 0);

    const_buffer_view advanced = view;
    advanced += 4;
    assert(advanced.data() == data + 4);
    assert(advanced.length() == 2);

    advanced += 100;
    assert(advanced.data() == data + 6);
    assert(advanced.length() == 0);
}

static void test_mutable_buffer_view_basic()
{
    std::cout << "[test_mutable_buffer_view_basic]\n";

    mutable_buffer_view empty;
    assert(empty.data() == 0);
    assert(empty.length() == 0);

    char data[8];
    std::memset(data, 0, sizeof(data));
    mutable_buffer_view view(data, sizeof(data));
    assert(view.data() == data);
    assert(view.size() == sizeof(data));

    std::memcpy(view.data(), "hello", 5);
    assert(std::string(data, 5) == "hello");

    const mutable_buffer_view& cview = view;
    assert(cview.data() == data);
    const void* p = cview.data();
    assert(p == data);

    const_buffer_view converted = view;
    assert(converted.data() == data);
    assert(converted.length() == sizeof(data));

    mutable_buffer_view at = view + 3;
    assert(at.data() == data + 3);
    assert(at.length() == sizeof(data) - 3);
    assert(at.size() == sizeof(data) - 3);

    mutable_buffer_view clamped = view + 100;
    assert(clamped.data() == data + sizeof(data));
    assert(clamped.length() == 0);

    at += 2;
    assert(at.data() == data + 5);
    assert(at.length() == sizeof(data) - 5);

    at += 100;
    assert(at.data() == data + sizeof(data));
    assert(at.length() == 0);
}

static void test_buffer_view_helpers()
{
    std::cout << "[test_buffer_view_helpers]\n";

    char raw[4] = { 'a', 'b', 'c', 'd' };
    const char* craw = raw;

    const_buffer_view cv = buffer_view(static_cast<const void*>(craw), 4);
    assert(cv.data() == raw);
    assert(cv.size() == 4);

    mutable_buffer_view mv = buffer_view(static_cast<void*>(raw), 4);
    assert(mv.data() == raw);
    assert(mv.size() == 4);

    const std::string s = "hello";
    const_buffer_view sv = buffer_view(s);
    assert(sv.data() == s.data());
    assert(sv.size() == s.size());

    std::vector<char> v(7, 'x');
    mutable_buffer_view vv = buffer_view(v);
    assert(vv.data() == v.data());
    assert(vv.size() == v.size());

    const std::vector<char>& cvref = v;
    const_buffer_view cvv = buffer_view(cvref);
    assert(cvv.data() == cvref.data());
    assert(cvv.size() == cvref.size());

    std::array<char, 5> a = {{ 'a', 'b', 'c', 'd', 'e' }};
    mutable_buffer_view av = buffer_view(a);
    assert(av.data() == a.data());
    assert(av.size() == a.size());

    static_assert(std::is_same<
        decltype(buffer_view(s)), const_buffer_view>::value,
        "const container should produce const_buffer_view");
    static_assert(std::is_same<
        decltype(buffer_view(v)), mutable_buffer_view>::value,
        "mutable container should produce mutable_buffer_view");
}

static void test_random_offsets()
{
    std::cout << "[test_random_offsets]\n";

    char data[128];
    for ( std::size_t i = 0; i < sizeof(data); ++i ) {
        data[i] = static_cast<char>(i);
    }

    std::mt19937 rng(20261218u);
    std::uniform_int_distribution<std::size_t> length_dist(0, sizeof(data));
    std::uniform_int_distribution<std::size_t> offset_dist(0, sizeof(data) * 2);

    for ( int i = 0; i < 1000; ++i ) {
        std::size_t len = length_dist(rng);
        std::size_t off = offset_dist(rng);

        const_buffer_view cv(data, len);
        const_buffer_view shifted = cv + off;
        std::size_t expected = off > len ? len : off;
        assert(shifted.length() == len - expected);
        assert(shifted.data() == data + expected);

        mutable_buffer_view mv(data, len);
        mv += off;
        assert(mv.length() == len - expected);
        assert(mv.data() == data + expected);
    }
}

int main()
{
    test_const_buffer_view_basic();
    test_mutable_buffer_view_basic();
    test_buffer_view_helpers();
    test_random_offsets();

    std::cout << "buffer_view tests passed\n";
    return 0;
}
