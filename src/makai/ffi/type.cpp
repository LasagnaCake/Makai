#include "type.hpp"

#include <ffi/ffi.h>

using namespace Makai::FFI;

Dictionary<Type>		Type::namedTypes	= {};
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
};

Type::Type() {
	impl = impl.create();
}

Type::~Type() {
	impl = impl.create();
}

Type Type::byID(Type::ID const id) {
	if (basicTypes.contains(id))
		return basicTypes[id];
	Type t;
	switch (id) {
		case ID::MFTI_VOID:		t.impl->type = &ffi_type_void;			namedTypes["void"] = t;	break;
		case ID::MFTI_BOOL:		t.impl->type = &ffi_type_uint8;			namedTypes["bool"] = t;	break;
		case ID::MFTI_U8:		t.impl->type = &ffi_type_uint8;			namedTypes["u8"] = t;	break;
		case ID::MFTI_I8:		t.impl->type = &ffi_type_sint8;			namedTypes["i8"] = t;	break;
		case ID::MFTI_U16:		t.impl->type = &ffi_type_uint16;		namedTypes["u16"] = t;	break;
		case ID::MFTI_I16:		t.impl->type = &ffi_type_sint16;		namedTypes["i16"] = t;	break;
		case ID::MFTI_U32:		t.impl->type = &ffi_type_uint32;		namedTypes["u32"] = t;	break;
		case ID::MFTI_I32:		t.impl->type = &ffi_type_sint32;		namedTypes["i32"] = t;	break;
		case ID::MFTI_U64:		t.impl->type = &ffi_type_uint64;		namedTypes["u64"] = t;	break;
		case ID::MFTI_I64:		t.impl->type = &ffi_type_sint64;		namedTypes["i64"] = t;	break;
		case ID::MFTI_F32:		t.impl->type = &ffi_type_float;			namedTypes["f32"] = t;	break;
		case ID::MFTI_F64:		t.impl->type = &ffi_type_double;		namedTypes["f64"] = t;	break;
		case ID::MFTI_F128:		t.impl->type = &ffi_type_longdouble;	namedTypes["f128"] = t;	break;
		case ID::MFTI_POINTER:	t.impl->type = &ffi_type_pointer;		namedTypes["ptr"] = t;	break;
	}
	basicTypes[id] = t;
	return t;
}

Nullable<Type> Type::byName(Makai::String const& name) {
	if (!namedTypes.contains(name)) return null;
	return namedTypes[name];
}

pointer Type::descriptor() const {
	if (impl->type) return impl->type;
	return impl->decl.raw();
}

Type Type::create(Makai::String const& name, Makai::List<Type> const& fields) {
	if (namedTypes.contains(name)) return namedTypes[name];
	Type t = tupleFor(fields);
	alias(name, t);
	return t;
}

bool Type::alias(Makai::String const& name, Type const& type) {
	if (namedTypes.contains(name)) return false;
	namedTypes[name] = type;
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
