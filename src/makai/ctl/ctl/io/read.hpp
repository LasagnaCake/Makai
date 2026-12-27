#ifndef CTL_IO_READ_H
#define CTL_IO_READ_H

#include "console.hpp"

CTL_NAMESPACE_BEGIN

namespace IO {
	template <class T = decltype(cin())>
	inline Nullable<String> readAll(usize const chunks = 256, T& source = cin()) {
		String buf;
		String data;
		buf.reserve(chunks, '\0');
		auto sx = source.tryRead(buf.data(), buf.size());
		while (sx) {
			if (sx.value() < buf.size()) break;
			else data += buf.sliced(0, sx.value());
			sx = source.tryRead(buf.data(), buf.size());
		}
		if (!sx) return null;
		else data += buf.sliced(0, sx.value());
		return data;
	}

	template <class T = decltype(cin())>
	inline Nullable<String> readLine(usize const chunks = 256, T& source = cin()) {
		String buf;
		String data;
		buf.reserve(chunks, '\0');
		auto sx = source.tryReadUntil('\n', buf.data(), buf.size());
		while (sx) {
			if (sx.value() < buf.size()) break;
			else data += buf.sliced(0, sx.value());
			sx = source.tryReadUntil('\n', buf.data(), buf.size());
		}
		if (!sx) return null;
		else data += buf.sliced(0, sx.value());
		return data;
	}
}
CTL_NAMESPACE_END

#endif
