#ifndef CTL_ASYNC_DEFER_H
#define CTL_ASYNC_DEFER_H

#include "../exnamespace.hpp"
#include "../container/functor.hpp"

CTL_NAMESPACE_BEGIN

/// @brief Function to be called at the start of a scope.
/// @note Cannot be directly heap-allocated.
struct Init {
	/// @brief Default constructor.
	constexpr Init() {}

	/// @brief Sets a function to be called at the start of the scope.
	/// @param f Function to call.
	constexpr Init(Functor<void()> const& f) {f();}

private:
	pointer operator new(usize);
	void operator delete(pointer);
	pointer operator new[](usize);
	void operator delete[](pointer);
};

CTL_NAMESPACE_END

#endif // CTL_ASYNC_DEFER_H
