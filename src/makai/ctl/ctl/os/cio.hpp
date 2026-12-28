#ifndef CTL_OS_CIO_H
#define CTL_OS_CIO_H

#include "../container/nullable.hpp"
#include <cstdio>

CTL_NAMESPACE_BEGIN

struct ICStreamHandler {
	constexpr virtual ref<FILE> open(cstring const path, cstring const mode)	= 0;
	constexpr virtual bool close(ref<FILE> const stream)						= 0;

	constexpr ICStreamHandler() {}

	virtual ~ICStreamHandler() {}

	constexpr ICStreamHandler(ICStreamHandler&&)		= delete;
	constexpr ICStreamHandler(ICStreamHandler const&)	= delete;

	constexpr ICStreamHandler& operator=(ICStreamHandler&&)			= delete;
	constexpr ICStreamHandler& operator=(ICStreamHandler const&)	= delete;

	template <Type::Subclass<ICStreamHandler> T>
	static ICStreamHandler& instance() {
		static T cio;
		return cio;
	}
};

template <auto OPEN = fopen, auto CLOSE = fclose>
struct CStreamHandler: ICStreamHandler {
	ref<FILE> open(cstring const path, cstring const mode) override final	{return OPEN(path, mode);		}
	bool close(ref<FILE> const stream) override final						{return CLOSE(stream) != -1;	}
};

using CFileHandler = CStreamHandler<fopen, fclose>;
using CPipeHandler = CStreamHandler<popen, pclose>;

namespace Base {
	// C-Style stream wrapper.
	struct CStream {
		constexpr CStream(ICStreamHandler& cio): cio(cio) {}

		constexpr CStream(ICStreamHandler& cio, cstring const path, cstring const mode): cio(cio)	{open(path, mode);	}
		constexpr CStream(ICStreamHandler& cio, ref<FILE> const stream): cio(cio)					{open(stream);		}

		constexpr CStream(CStream&&)		= delete;
		constexpr CStream(CStream const&)	= delete;

		constexpr CStream& operator=(CStream&&)			= delete;
		constexpr CStream& operator=(CStream const&)	= delete;

		constexpr ~CStream() {close();}

		constexpr bool isOpen() const {
			return stream;
		}

		constexpr CStream& open(cstring const path, cstring const mode) {
			if (isOpen()) return *this;
			managed = true;
			stream = cio.open(path, mode);
			return *this;
		}

		constexpr CStream& open(ref<FILE> const cstream) {
			if (isOpen()) return *this;
			managed = false;
			stream = cstream;
			return *this;
		}

		constexpr CStream& close() {
			if (!isOpen()) return *this;
			if (!managed) return *this;
			if (stream) cio.close(stream);
			stream = nullptr;
			return *this;
		}

		constexpr CStream& go(usize const pos) {
			if (!isOpen()) return *this;
			fseek(stream, pos, SEEK_SET);
			return *this;
		}

		constexpr usize position() const {
			if (!isOpen()) return -1;
			return ftell(stream);
		}

		template <class T>
		constexpr Nullable<usize> tryRead(ref<T> const out, usize const count = 1) {
			if (!count) return usize{0};
			if (!isOpen()) return null;
			if (!out) return null;
			auto const total = fread(out, sizeof(T), count, stream);
			if (ferror(stream)) return null;
			if (!total) return null;
			return total;
		}

		template <class T>
		constexpr Nullable<usize> tryReadUntil(T const& end, ref<T> out, usize count = 1) {
			if (!isOpen()) return null;
			if (!out) return null;
			usize total = 0;
			while (count) {
				total += fread(out++, sizeof(T), 1, stream);
				if (ferror(stream))
					return null;
				if (*(out-1) == end) break;
				--count;
			}
			return total - 1;
		}

		template <class T>
		constexpr bool tryWrite(ref<T const> const data, usize const count = 1) {
			if (!isOpen()) return false;
			if (!data) return false;
			auto const total = fwrite(data, sizeof(T), count, stream);
			if (count && !total) return false;
			return !ferror(stream);
		}

		template <class T, usize N>
		constexpr bool tryWrite(As<T const[N]> const& what) {
			return tryWrite<T>(what, N);
		}

		constexpr ref<FILE> handle() const {return stream;}

		bool atEnd() const {
			return feof(stream);
		}

	private:
		ICStreamHandler& cio;
		ref<FILE> stream = nullptr;
		bool managed = false;
	};
}

using BaseCStream = Base::CStream;

template <Type::Subclass<ICStreamHandler> T>
struct CStream: Base::CStream {
	constexpr CStream(): Base::CStream(ICStreamHandler::instance<T>()) {}
	constexpr CStream(cstring const path, cstring const mode): Base::CStream(ICStreamHandler::instance<T>(), path, mode)	{}
	constexpr CStream(ref<FILE> const stream): Base::CStream(ICStreamHandler::instance<T>(), stream)						{}
};

CTL_NAMESPACE_END

#endif
