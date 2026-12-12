#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_RANDOM_MASK_GENERATOR_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_RANDOM_MASK_GENERATOR_HPP_

#include <cstdint>
#include <random>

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

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_RANDOM_MASK_GENERATOR_HPP_
