#ifndef _LCY_BYTRA_HTTP_MESSAGE_HPP_
#define _LCY_BYTRA_HTTP_MESSAGE_HPP_

#include "lcy/bytra/http/version.hpp"
#include "lcy/bytra/http/detail/header_fields.hpp"

namespace lcy
{
namespace bytra
{
namespace http
{
namespace detail
{

template <
    typename IsRequest,
    typename DynamicBuffer
>
class message :
    public header_fields
{
public:
    typedef IsRequest is_request_type;
    typedef DynamicBuffer dynamic_buffer_type;

public:
    explicit message(version v = version::http_1_1) :
        version_(v) {}

    bool is_request() const
    {
        return is_request_type::value;
    }

    version get_version() const
    {
        return version_;
    }

    void set_version(version v)
    {
        version_ = v;
    }

    dynamic_buffer_type& body_container()
    {
        return body_container_;
    }

    const dynamic_buffer_type& body_container() const
    {
        return body_container_;
    }

private:
    version version_;
    dynamic_buffer_type body_container_;
};

struct request_tag { static constexpr bool value = true; };
struct response_tag { static constexpr bool value = false; };

}   // namespace detail
}   // namespace http
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_HTTP_MESSAGE_HPP_