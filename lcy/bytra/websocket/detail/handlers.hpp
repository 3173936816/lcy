#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_HANDLERS_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_HANDLERS_HPP_

#include <cstdint>
#include <random>

#include "lcy/bytra/websocket/control_frame.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

class random_mask_generator
{
public:
    random_mask_generator() : engine_(seed()) {}

    std::uint32_t operator()()
    {
        return static_cast<std::uint32_t>(engine_());
    }

private:
    static std::uint32_t seed()
    {
        std::random_device device;
        return static_cast<std::uint32_t>(device());
    }

    std::mt19937 engine_;
};

struct noop_control_handler
{
    void operator()(const control_frame&) const {}
};

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_HANDLERS_HPP_
