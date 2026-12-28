#ifndef CTL_OS_CPIPE_H
#define CTL_OS_CPIPE_H

#include "../container/nullable.hpp"
#include "cio.hpp"

CTL_NAMESPACE_BEGIN

// C-Style pipe wrapper.
using CPipe = CStream<CPipeAdapter>;

inline CPipe& pin() {
	static CPipe file{stdin};
	return file;
}

inline CPipe& pout() {
	static CPipe file{stdout};
	return file;
}

inline CPipe& perr() {
	static CPipe file{stderr};
	return file;
}

CTL_NAMESPACE_END

#endif
