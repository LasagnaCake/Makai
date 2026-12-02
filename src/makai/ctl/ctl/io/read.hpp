#ifndef CTL_IO_READ_H
#define CTL_IO_READ_H

#include "console.hpp"

CTL_NAMESPACE_BEGIN

namespace IO {
	inline Nullable<String> readAll(usize const chunks = 255) {
		String buf;
		String data;
		buf.reserve(chunks, '\0');
		auto sx = cin().tryRead(buf.data(), buf.size());
		while (sx) {
			if (sx.value() < buf.size()) break;
			else data += buf.sliced(0, sx.value());
			sx = cin().tryRead(buf.data(), buf.size());
		}
		if (!sx) return null;
		else data += buf.sliced(0, sx.value());
		return data;
	}

	inline Nullable<String> readLine(usize const chunks = 255) {
		String buf;
		String data;
		buf.reserve(chunks, '\0');
		auto sx = cin().tryReadUntil('\n', buf.data(), buf.size());
		while (sx) {
			if (sx.value() < buf.size()) break;
			else data += buf.sliced(0, sx.value());
			sx = cin().tryReadUntil('\n', buf.data(), buf.size());
		}
		if (!sx) return null;
		else data += buf.sliced(0, sx.value());
		return data;
	}
}
CTL_NAMESPACE_END

#endif
