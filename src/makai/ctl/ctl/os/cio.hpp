#ifndef CTL_OS_CIO_H
#define CTL_OS_CIO_H

#include "../container/nullable.hpp"
#include <cstdio>

CTL_NAMESPACE_BEGIN

struct ICAdaptor {
	virtual ref<FILE> open(cstring const path, cstring const mode)	= 0;
	virtual bool close(ref<FILE> const stream)						= 0;

	virtual ~ICAdaptor() {}

	constexpr ICAdaptor(ICAdaptor&&)		= delete;
	constexpr ICAdaptor(ICAdaptor const&)	= delete;

	constexpr ICAdaptor& operator=(ICAdaptor&&)			= delete;
	constexpr ICAdaptor& operator=(ICAdaptor const&)	= delete;

	template <Type::Subclass<ICAdaptor> T>
	constexpr static ICAdaptor& instance() {
		static T cio{};
		return cio;
	}
};

struct CFileAdaptor: ICAdaptor {
	ref<FILE> open(cstring const path, cstring const mode) override {
		return fopen(path, mode);
	}

	virtual bool close(ref<FILE> const stream) {
		return fclose(stream) != -1;
	}
};

struct CPipeAdaptor: ICAdaptor {
	ref<FILE> open(cstring const path, cstring const mode) override {
		return popen(path, mode);
	}

	virtual bool close(ref<FILE> const stream) {
		return pclose(stream) != -1;
	}
};

namespace Base {
	// C-Style stream wrapper.
	struct CStream {
		constexpr CStream(ICAdaptor& cio): cio(cio) {}

		constexpr CStream(ICAdaptor& cio, cstring const path, cstring const mode): cio(cio)	{open(path, mode);	}
		constexpr CStream(ICAdaptor& cio, ref<FILE> const stream): cio(cio)					{open(stream);		}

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
		ICAdaptor& cio;
		ref<FILE> stream = nullptr;
		bool managed = false;
	};
}

using BaseCStream = Base::CStream;

template <Type::Subclass<ICAdaptor> T>
struct CStream: Base::CStream {
	constexpr CStream(): CStream(ICAdaptor::instance<T>()) {}
	constexpr CStream(cstring const path, cstring const mode): CStream(ICAdaptor::instance<T>(), path, mode)	{}
	constexpr CStream(ref<FILE> const stream): CStream(ICAdaptor::instance<T>(), stream)						{}
};

CTL_NAMESPACE_END

#endif
