#include "function.hpp"

using namespace Makai::FFI;

struct Function::Impl {
	ffi_cif cif;
};

Function::Function(pointer const invoker, Type const& ret, Makai::List<Type> const& args, Makai::List<Type> const& vargs) {

}
