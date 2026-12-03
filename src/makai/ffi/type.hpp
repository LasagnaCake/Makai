#ifndef MAKAILIB_FFI_TYPE_H
#define MAKAILIB_FFI_TYPE_H

#include "../compat/ctl.hpp"

namespace Makai::FFI {
	struct Array;

	struct Type: Ordered {
		struct Impl;

		enum class ID: u64 {
			MFTI_VOID,
			MFTI_BOOL,
			MFTI_I8,
			MFTI_I16,
			MFTI_I32,
			MFTI_I64,
			MFTI_U8,
			MFTI_U16,
			MFTI_U32,
			MFTI_U64,
			MFTI_F32,
			MFTI_F64,
			MFTI_F128,
			MFTI_POINTER,
			MFTI_MAX_TYPE_IDS
		};

		pointer descriptor() const;

		static Nullable<Type> byName(String const& name);
		static Type byID(ID const id);

		static Type create(String const& name, List<Type> const& fields);
		static bool alias(String const& name, Type const& type);

		static Type arrayFor(Array const& type);
		static Type tupleFor(List<Type> const& types);
		[[CTL_UNAVAILABLE("Unimplemented yet!")]]
		static Type unionFor(List<Type> const& types);

		OrderType operator <=>(Type const& other) const;

		Type(Type const&);
		Type& operator=(Type const&);

		~Type();

	private:
		Type();

		AtomicCell<Impl> impl;

		static Dictionary<Type>			namedTypes;
		static Map<ID, Type>			basicTypes;
		static Map<Array, Type>			arrays;
		static Map<List<Type>, Type>	unions;
		static Map<List<Type>, Type>	tuples;
	};

	struct Array {
		Type	base;
		usize	size;

		Ordered::OrderType operator <=>(Array const& other) const {
			return (
				base <=> other.base
			&&	size <=> other.size
			);
		}
	};
}

#endif
