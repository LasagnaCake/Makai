#ifndef CTL_IO_CONSOLE_H
#define CTL_IO_CONSOLE_H

#include "../namespace.hpp"
#include "../meta/fold.hpp"
#include "../cpperror.hpp"
#include "../interface/core.hpp"
#include "../compat/stream.hpp"
#include "../os/cfile.hpp"

CTL_NAMESPACE_BEGIN

/// @brief Console I/O.
struct Console {
	static void write(cstring const data, usize const size) {
		cout().tryWrite(data, size);
	}

	template <usize N>
	static void write(scstring<N> const& what) {
		write(what, N);
	}

	template <class T> static void write(T const& what);

	template <class T>
	static void write(T const& what)
	requires (
		requires (T t) {
			{write(t.data(), t.size())};
		}
	) {
		write(what.data(), what.size());
	}
};

CTL_NAMESPACE_END

#endif // CTL_IO_CONSOLE_H
