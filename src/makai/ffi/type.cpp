#include "type.hpp"

#include <ffi/ffi.h>

using namespace Makai::FFI;

Dictionary<TypeHash>	Type::aliases		= {};
Map<TypeHash, Type>		Type::namedTypes	= {};
Map<ID, Type>			Type::basicTypes	= {};
Map<Type::Array, Type>	Type::arrays		= {};
Map<List<Type>, Type>	Type::unions		= {};

Makai::Init initer {
	[] {
		for (usize i = 0; i < Makai::enumcast(ID::MFTI_MAX_TYPE_IDS); ++i)
			Type::byID(Makai::Cast::as<ID>(i));
	}
};

struct Type::Impl {
	ref<ffi_type>			type = nullptr;
	AtomicCell<ffi_type>	decl;
	List<Type>				fields;
	TypeHash				hash;
};

Type::Type() {
	impl = impl.create();
}

Type::~Type() {
	impl = impl.create();
}

struct _Junk1 {
	u8 junk[(Makai::ctsprng<usize>() % 64) + 1];
};

struct _Junk2 {
	u8 junk[(Makai::ctsprng<usize>() % 64) + 1];
};

Type Type::byID(Type::ID const id) {
	if (basicTypes.contains(id))
		return basicTypes[id];
	Type t;
	TypeHash tid = TypeHash::forType<_Junk1>();
	t.impl->hash = tid;
	tid.hash[0] += Makai::hash(Makai::toString(Makai::enumcast(id)));
	tid.hash[1] -= Makai::hash(Makai::toString(tid.hash[0]));
	tid.hash[2] += Makai::ctsprng<usize>();
	tid.hash[3] -= Makai::hash(Makai::toString(fields.size()));
	namedTypes[tid] = t;
	switch (id) {
		case ID::MFTI_VOID:		t.impl->type = &ffi_type_void;			alias(t, TypeHash::forType<void>(), "void");										break;
		case ID::MFTI_BOOL:		t.impl->type = &ffi_type_uint8;			alias(t, TypeHash::forType<bool>(), "bool", "boolean");								break;
		case ID::MFTI_U8:		t.impl->type = &ffi_type_uint8;			alias(t, TypeHash::forType<u8>(), "u8", "uint8", "byte");							break;
		case ID::MFTI_I8:		t.impl->type = &ffi_type_sint8;			alias(t, TypeHash::forType<i8>(), "i8", "int8", "char", "sbyte");					break;
		case ID::MFTI_U16:		t.impl->type = &ffi_type_uint16;		alias(t, TypeHash::forType<u16>(), "u16", "uint16", "word");						break;
		case ID::MFTI_I16:		t.impl->type = &ffi_type_sint16;		alias(t, TypeHash::forType<i16>(), "i16", "int16", "sword");						break;
		case ID::MFTI_U32:		t.impl->type = &ffi_type_uint32;		alias(t, TypeHash::forType<u32>(), "u32", "uint32", "dword");						break;
		case ID::MFTI_I32:		t.impl->type = &ffi_type_sint32;		alias(t, TypeHash::forType<i32>(), "i32", "int32", "sdword");						break;
		case ID::MFTI_U64:		t.impl->type = &ffi_type_uint64;		alias(t, TypeHash::forType<u64>(), "u64", "uint64", "qword");						break;
		case ID::MFTI_I64:		t.impl->type = &ffi_type_sint64;		alias(t, TypeHash::forType<i64>(), "i64", "int64", "sqword");						break;
		case ID::MFTI_F32:		t.impl->type = &ffi_type_float;			alias(t, TypeHash::forType<f32>(), "f32", "float32", "float");						break;
		case ID::MFTI_F64:		t.impl->type = &ffi_type_double;		alias(t, TypeHash::forType<f64>(), "f64", "float64", "double");						break;
		case ID::MFTI_F128:		t.impl->type = &ffi_type_longdouble;	alias(t, TypeHash::forType<f128>(), "f128", "float128", "long double", "ldouble");	break;
		case ID::MFTI_POINTER:	t.impl->type = &ffi_type_pointer;		alias(t, TypeHash::forType<pointer>(), "ptr", "pointer", "void*");					break;
	}
	basicTypes[id] = t;
	return t;
}

Nullable<Type> Type::byName(Makai::String const& name) {
	if (!aliases.contains(name)) return null;
	if (!namedType.contains(aliases[name])) return null;
	return namedTypes[aliases[name]];
}

pointer Type::descriptor() const {
	if (impl->type) return impl->type;
	return impl->decl.raw();
}

Type Type::create(Makai::String const& name, Makai::List<Type> const& fields, Nullable<TypeHash> const& hash) {
	if (auto const t = byName(name)) return *t;
	TypeHash id;
	if (!hash) {
		id = TypeHash::forType<_Junk2>();
		id.hash[0] += Makai::hash(name);
		id.hash[1] -= Makai::hash(Makai::toString(id.hash[0]));
		id.hash[2] += Makai::ctsprng<usize>();
		id.hash[3] -= Makai::hash(Makai::toString(fields.size()));
	} else id = *hash;
	if (namedTypes.contains(id)) return  namedTypes[name];
	Type t = tupleFor(fields);
	t.impl->hash = id;
	alias(t, name);
	return t;
}

bool Type::alias(Type const& type, Makai::String const& name) {
	if (aliases.contains(name)) return false;
	if (auto const hash = type.hash()) {
		if (namedTypes.contains(*hash))
			aliases[name] = *hash;
		else return false;
	} else return false;
	return true;
}

bool Type::alias(Type const& type, Makai::TypeHash const& hash) {
	if (namedTypes.contains(hash)) return false;
	namedTypes[hash] = type;
	return true;
}

Type Type::tupleFor(Makai::List<Type> const& fields) {
	if (tuples.contains(fields)) return tuples[fields];
	Type t;
	auto& decl = *(t.impl->decl = t.impl->decl.create());
	MX::memzero(&decl);
	t.impl->fields = fields;
	decl.type = FFI_TYPE_STRUCT;
	decl.elements = new As<ref<ffi_type>[fields.size()+1]>;
	for (auto const& [field, index]: Makai::Range::expand(fields))
		decl.elements[index] = (ref<ffi_type>)field.descriptor();
	decl.elements[fields.size()] = NULL;
	tuples[fields] = t;
	return t;
}

Type Type::arrayFor(Type::Array const& array) {
	if (arrays.contains(array)) return arrays[array];
	Type t = tupleFor(Makai::List<Type>(array.size, array.base));
	arrays[array] = t;
	return t;
}

Type::OrderType Type::operator <=>(Type const& other) const {
	return impl <=> other.impl;
}

Type::Type(Type const& other)				{impl = other.impl;					}
Type& Type::operator=(Type const& other)	{impl = other.impl; return *this;	}


Makai::Nullable<Makai::TypeHash> Type::hash() const {
	if (impl) return impl->hash;
	return null;
}
