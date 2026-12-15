#ifndef CTL_OS_CFILE_H
#define CTL_OS_CFILE_H

#include "../container/nullable.hpp"
#include <cstdio>

CTL_NAMESPACE_BEGIN

// C-Style file wrapper.
struct CFile {
	constexpr CFile() {}

	constexpr CFile(ref<FILE> const file) {open(file);}

	constexpr CFile(cstring const path, cstring const mode) {open(path, mode);}

	constexpr CFile(CFile&&)		= delete;
	constexpr CFile(CFile const&)	= delete;

	constexpr CFile& operator=(CFile&&)			= delete;
	constexpr CFile& operator=(CFile const&)	= delete;

	constexpr ~CFile() {close();}

	constexpr bool isOpen() const {
		return file;
	}

	constexpr CFile& open(cstring const path, cstring const mode) {
		if (isOpen()) return *this;
		managed = true;
		file = fopen(path, mode);
		return *this;
	}

	constexpr CFile& open(ref<FILE> const cfile) {
		if (isOpen()) return *this;
		managed = false;
		file = cfile;
		return *this;
	}

	constexpr CFile& close() {
		if (!isOpen()) return *this;
		if (!managed) return *this;
		if (file) fclose(file);
		file = nullptr;
		return *this;
	}

	constexpr CFile& go(usize const pos) {
		if (!isOpen()) return *this;
		fseek(file, pos, SEEK_SET);
		return *this;
	}

	constexpr usize position() const {
		if (!isOpen()) return -1;
		return ftell(file);
	}

	template <class T>
	constexpr Nullable<usize> tryRead(ref<T> const out, usize const count = 1) {
		if (!count) return usize{0};
		if (!isOpen()) return null;
		if (!out) return null;
		auto const total = fread(out, sizeof(T), count, file);
		if (ferror(file)) return null;
		if (!total) return null;
		return total;
	}

	template <class T>
	constexpr Nullable<usize> tryReadUntil(T const& end, ref<T> out, usize count = 1) {
		if (!isOpen()) return null;
		if (!out) return null;
		usize total = 0;
		while (count) {
			total += fread(out++, sizeof(T), 1, file);
			if (ferror(file))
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
		auto const total = fwrite(data, sizeof(T), count, file);
		if (count && !total) return false;
		return !ferror(file);
	}

	template <class T, usize N>
	constexpr bool tryWrite(As<T const[N]> const& what) {
		return tryWrite<T>(what, N);
	}

	constexpr ref<FILE> handle() const {return file;}

	bool atEnd() const {
		return feof(file);
	}

private:
	ref<FILE> file = nullptr;
	bool managed = false;
};

inline CFile& cin() {
	static CFile file{stdin};
	return file;
}

inline CFile& cout() {
	static CFile file{stdout};
	return file;
}

inline CFile& cerr() {
	static CFile file{stderr};
	return file;
}

CTL_NAMESPACE_END

#endif
