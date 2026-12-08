#ifndef _LCY_ASIO_DETAIL_CONDITIONALLY_MUTEX_HPP_
#define _LCY_ASIO_DETAIL_CONDITIONALLY_MUTEX_HPP_

#include <mutex>

#include "lcy/noncopyable.hpp"

namespace lcy
{
namespace asio
{
namespace detail
{

class conditionally_mutex :
	private noncopyable
{
public:
	explicit conditionally_mutex(bool enable_lock = true)
		: enable_lock_(enable_lock) {}

	void lock()
	{
		if ( enable_lock_ ) {
			mutex_.lock();
		}
	}

	void unlock()
	{
		if ( enable_lock_ ) {
			mutex_.unlock();
		}
	}

	bool enable_lock() const
	{
		return enable_lock_;
	}

	std::mutex& get_mutex()
	{
		return mutex_;
	}

private:
	bool enable_lock_;
	std::mutex mutex_;
};

}	// namespace detail
}	// namespace asio
}	// namespace lcy

#endif	// _LCY_ASIO_DETAIL_CONDITIONALLY_MUTEX_HPP_
