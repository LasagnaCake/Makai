#ifndef CTL_OS_CFILE_H
#define CTL_OS_CFILE_H

#include "../container/nullable.hpp"
#include "cio.hpp"

CTL_NAMESPACE_BEGIN

// C-Style file wrapper.
using CFile = CStream<CFileHandler>;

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
