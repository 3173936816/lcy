#ifndef _LCY_NONCOPYABLE_HPP_
#define _LCY_NONCOPYABLE_HPP_

namespace lcy
{

class noncopyable
{
protected:
	noncopyable() {}
	~noncopyable() {}

private:
	noncopyable(const noncopyable&);
	noncopyable& operator=(const noncopyable&);
};

}	// namespace lcy

#endif	// _LCY_NONCOPYABLE_HPP_
