#ifndef CTL_OS_ENDIAN_H
#define CTL_OS_ENDIAN_H

#include "../namespace.hpp"
#include "../ctypes.hpp"

CTL_NAMESPACE_BEGIN

/// @brief Operating system (and related) facilities.
namespace OS {
	consteval bool isLittleEndian() {
		return CTL_TARGET_ORDER == CTL_ORDER_LE;
	}

	consteval bool isBigEndian() {
		return CTL_TARGET_ORDER == CTL_ORDER_BE;
	}
}

CTL_NAMESPACE_END

#endif
