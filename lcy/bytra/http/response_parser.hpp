#ifndef _LCY_BYTRA_HTTP_RESPONSE_PARSER_HPP_
#define _LCY_BYTRA_HTTP_RESPONSE_PARSER_HPP_

#include "lcy/bytra/http/response.hpp"
#include "lcy/bytra/http/detail/basic_parser.hpp"

namespace lcy
{
namespace bytra
{
namespace http
{

template <typename DynamicBuffer>
using response_parser = detail::basic_parser<
    response<DynamicBuffer>
>;

}   // namespace http
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_HTTP_RESPONSE_PARSER_HPP_