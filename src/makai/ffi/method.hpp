#ifndef MAKAILIB_FFI_METHOD_H
#define MAKAILIB_FFI_METHOD_H

#include "type.hpp"

namespace Makai::FFI {
	struct Method {
		struct Impl;

		Method(
			pointer const invoker,
			Type const& result = Type::byID(Type::ID::MFTI_VOID),
			List<Type> const& arguments = {},
			List<Type> const& variadics = {}
		);

		template <class F>
		struct Descriptor;

		template <class R, class... Args>
		struct Descriptor<R(Args...)> {
			Type result;
			List<Type> arguments;

			static Descriptor selfDescribe() {
				Descriptor desc;
				desc.result = Type::byType<R>();
				desc.arguments = List<Type>::from(
					Type::byType<Args>()...
				);
			}
		};

		template <class T>
		static Method describe(T& fn) {
			Descriptor<T> desc = desc.selfDescribe();
			return {(pointer)&fn, desc.result, desc.arguments};
		}

	private:
		AtomicCell<Impl> impl;
	};
}

#endif
