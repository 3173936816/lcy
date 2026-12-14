#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_THROW_WEBSOCKET_EXCEPTION_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_THROW_WEBSOCKET_EXCEPTION_HPP_

#include <exception>
#include <string>
#include <utility>

#include "lcy/system/error.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

class websocket_exception :
    public std::exception
{
public:
    explicit websocket_exception(std::string errmsg) :
        errmsg_(std::move(errmsg)) {}

    const char* what() const noexcept override
    {
        return errmsg_.c_str();
    }

private:
    std::string errmsg_;
};

inline void throw_websocket_exception(lcy::system::error_code ec,
    std::string usermsg)
{
    std::string msg = "websocket:{" + usermsg + "}: " + ec.message();
    throw websocket_exception(std::move(msg));
}

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_THROW_WEBSOCKET_EXCEPTION_HPP_
