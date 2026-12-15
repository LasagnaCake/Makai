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
		static Nullable<Type> byTypeHash(TypeHash const& hash);
		static Type byID(ID const id);

		static Type create(String const& name, List<Type> const& fields, Nullable<TypeHash> const& hash = null);
		static bool alias(Type const& type, String const& name);
		static bool alias(Type const& type, TypeHash const& hash);

		template <class... Args>
		static usize alias(Type const& type, Args const&... args)
		requires (sizeof...(Args) > 2 && (... && Makai::Type::CanBecomeOneOf<Args, String, TypeHash>)) {
			return (... + Cast::as<usize>(aliasHelper(type, args)));
		}

		static Type arrayFor(Array const& type);
		static Type tupleFor(List<Type> const& types);
		[[CTL_UNAVAILABLE("Unimplemented yet!")]]
		static Type unionFor(List<Type> const& types);

		OrderType operator <=>(Type const& other) const;

		Type(Type const&);
		Type& operator=(Type const&);

		template <class T>
		consteval static Nullable<ID> idOf() {
			using enum ID;
			if constexpr (Makai::Type::Equal<T, void>)	return MFTI_VOID;
			if constexpr (Makai::Type::Equal<T, bool>)	return MFTI_BOOL;
			if constexpr (Makai::Type::Equal<T, i8>)	return MFTI_I8;
			if constexpr (Makai::Type::Equal<T, u8>)	return MFTI_U8;
			if constexpr (Makai::Type::Equal<T, i16>)	return MFTI_I16;
			if constexpr (Makai::Type::Equal<T, u16>)	return MFTI_U16;
			if constexpr (Makai::Type::Equal<T, i32>)	return MFTI_I32;
			if constexpr (Makai::Type::Equal<T, u32>)	return MFTI_U32;
			if constexpr (Makai::Type::Equal<T, i64>)	return MFTI_I64;
			if constexpr (Makai::Type::Equal<T, u64>)	return MFTI_U64;
			if constexpr (Makai::Type::Equal<T, f32>)	return MFTI_F32;
			if constexpr (Makai::Type::Equal<T, f64>)	return MFTI_F64;
			if constexpr (Makai::Type::Equal<T, f128>)	return MFTI_F128;
			if constexpr (Makai::Type::Pointer<T>)		return MFTI_POINTER;
			return null;
		}

		template <class T>
		static Type byType() {
			if constexpr (auto const id = idOf<T>()) return byID(*id);
			else return byTypeHash(TypeHash::forType<T>());
		}

		~Type();

		Nullable<TypeHash> hash() const;

	private:
		template <class TArg>
		static bool aliasHelper(Type const& type, TArg const& arg) {
			if constexpr (Makai::Type::CanBecome<TArg, TypeHash>)
				return alias(type, Cast::as<String>(arg));
			else return alias(type, Cast::as<TypeHash>(arg));
		}

		Type();

		AtomicCell<Impl> impl;

		static Dictionary<TypeHash>		aliases;
		static Map<TypeHash, Type>		namedTypes;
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
