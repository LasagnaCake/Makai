#ifndef MAKAILIB_FFI_FUNCTION_H
#define MAKAILIB_FFI_FUNCTION_H

#include "type.hpp"

namespace Makai::FFI {
	struct Function {
		struct Impl;

		Function(
			pointer const invoker,
			Type const result = Type::byID(Type::ID::MFTI_VOID),
			List<Type> const& arguments = {},
			List<Type> const& variadics = {}
		);

	private:
		AtomicCell<Impl> impl;
	};
}

#endif
