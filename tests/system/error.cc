// test_system_error.cc
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>

#include "lcy/system/error.hpp"

#define CUSTOM_ERROR_MAP(XX)    \
    XX(success, 0, Success)     \
    XX(failure, 1, Failure)     \
    XX(eof,     3, End of file)

enum custom_error
{
#define XX(xx_errnum, xx_custom_errnum, xx_msg) \
        xx_errnum = xx_custom_errnum,
    CUSTOM_ERROR_MAP(XX)
#undef XX
};

class custom_category :
    public lcy::system::error_category
{
private:
    friend const custom_category& fetch_custom_category();

    custom_category() {}

public:
    const char* name() const override
    {
        return "custom";
    }

    const char* message(int errnum) const override
    {
#define XX(xx_errnum, xx_custom_errnum, xx_msg) \
            if ( errnum == xx_custom_errnum ) { return #xx_msg; }
        CUSTOM_ERROR_MAP(XX)
#undef XX
        return "Unknown";
    }
};

inline const custom_category& fetch_custom_category()
{
    static custom_category m;
    return m;
}

static void test_system_category()
{
    std::cout << "[test_system_category]\n";

    const lcy::system::error_category& cat = lcy::system::fetch_system_category();
    assert(std::string(cat.name()) == "system");
    assert(&lcy::system::fetch_system_category() == &cat);

    lcy::system::error_code def;
    assert(!def);
    assert(static_cast<int>(def) == 0);
    assert(std::string(def.message()) == std::string(::strerror(0)));
    assert(std::string(def.get_category().name()) == "system");
}

static void test_all_system_errors()
{
    std::cout << "[test_all_system_errors]\n";

#define XX(xx_errnum, xx_system_errnum)                                 \
    do {                                                                \
        lcy::system::error_code ec(lcy::system::error::xx_errnum);      \
        assert(static_cast<int>(ec) == xx_system_errnum);               \
        assert(std::string(ec.message())                                \
            == std::string(::strerror(xx_system_errnum)));              \
        assert(std::string(ec.get_category().name()) == "system");       \
        lcy::system::error_code same(lcy::system::error::xx_errnum);     \
        assert(ec == same);                                             \
        assert(!(ec != same));                                          \
    } while ( 0 );
    LCY_SYSTEM_ERROR_NUMBER_MAP(XX)
#undef XX

    lcy::system::error_code a(lcy::system::error::bad_file_descriptor);
    lcy::system::error_code b(lcy::system::error::connection_reset);
    assert(a != b);
    assert(!(a == b));
}

static void test_custom_category()
{
    std::cout << "[test_custom_category]\n";

    const custom_category& cat = fetch_custom_category();
    assert(std::string(cat.name()) == "custom");
    assert(&fetch_custom_category() == &cat);

#define XX(xx_errnum, xx_custom_errnum, xx_msg)                         \
    do {                                                                \
        lcy::system::error_code ec(                                     \
            custom_error::xx_errnum, fetch_custom_category());          \
        assert(static_cast<int>(ec) == xx_custom_errnum);               \
        assert(std::string(ec.message()) == #xx_msg);                   \
        assert(std::string(ec.get_category().name()) == "custom");       \
        lcy::system::error_code same(                                   \
            custom_error::xx_errnum, fetch_custom_category());          \
        assert(ec == same);                                             \
    } while ( 0 );
    CUSTOM_ERROR_MAP(XX)
#undef XX

    lcy::system::error_code unknown(99, fetch_custom_category());
    assert(std::string(unknown.message()) == "Unknown");

    // Same numeric value from different categories must not compare equal.
    lcy::system::error_code custom_eof(
        custom_error::eof, fetch_custom_category());
    lcy::system::error_code system_eof(3);
    assert(custom_eof != system_eof);
    assert(static_cast<int>(custom_eof) == 3);
    assert(static_cast<int>(system_eof) == 3);
}

int main()
{
    test_system_category();
    test_all_system_errors();
    test_custom_category();

    std::cout << "system error tests passed\n";
    return 0;
}
