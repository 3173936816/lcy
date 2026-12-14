#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_ERROR_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_ERROR_HPP_

#include "lcy/system/error.hpp"
#include "lcy/bytra/websocket/error.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

class websocket_category :
    public lcy::system::error_category
{
private:
    friend const lcy::system::error_category& fetch_websocket_category();

    websocket_category() {}

public:
    const char* name() const override
    {
        return "bytra.websocket";
    }

    const char* message(int errnum) const override
    {
        switch ( errnum ) {
        #define XX(xx_errnum, xx_custom_num, xx_errmsg) \
            case xx_errnum : { return #xx_errmsg; break; }
            LCY_BYTRA_WEBSOCKET_ERROR_NUMBER_MAP(XX)
        #undef XX
            default : { return "Unknown error"; }
        }
    }
};

inline const lcy::system::error_category& fetch_websocket_category()
{
    static websocket_category m;
    return m;
}

inline lcy::system::error_code make_websocket_error_code(
    int errnum = lcy::bytra::websocket::error::success)
{
    return lcy::system::error_code(errnum, fetch_websocket_category());
}

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_ERROR_HPP_
