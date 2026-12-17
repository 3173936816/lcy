#ifndef _LCY_OBJECT_POOL_HPP_
#define _LCY_OBJECT_POOL_HPP_

#include <list>
#include <memory>
#include <unordered_map>

#include "lcy/noncopyable.hpp"

namespace lcy
{

template <typename Object>
class object_pool :
	public noncopyable
{
public:
	typedef Object object_type;

public:
	~object_pool()
	{
		for ( auto ob : live_list_ ) {
			delete ob;
		}
		for ( auto ob : free_list_ ) {
			delete ob;
		}
	}

	template <typename ...Args>
	object_type* alloc(Args&&... args)
	{
		object_type* ob = 0;

		if ( free_list_.empty() ) {
			ob = new object_type(std::forward<Args>(args)...);
		} else {
			ob = free_list_.front();
			free_list_.pop_front();
		}
		live_list_.push_front(ob);
		live_list_index_.insert({ob, live_list_.begin()});

		return ob;
	}

	void free(object_type* ob)
	{
		auto iter = live_list_index_.find(ob);
		if ( iter != live_list_index_.end() ) {
			live_list_.erase(iter->second);
			live_list_index_.erase(iter);

			free_list_.push_front(ob);
		}
	}

	void get_live_objects(std::list<object_type*>& ob_list) const
	{
		ob_list = live_list_;
	}

private:
	std::list<object_type*> live_list_;
	std::list<object_type*> free_list_;

	std::unordered_map<
		object_type*,
		typename std::list<
			object_type*
		>::iterator
	> live_list_index_; 
};

}	// namespace lcy

#endif	// _LCY_OBJECT_POOL_HPP_
