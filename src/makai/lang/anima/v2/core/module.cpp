#include "module.hpp"
#include "../../../../pack/pack.hpp"

using namespace Makai;
using namespace Makai::Anima::V2::Core;

static bool valueExists(Makai::Data::Value const& v) {
	MAKAILIB_DEBUGLN_FULL("WHAT? ", !v.isUndefined());
	return !v.isUndefined();
}

static void deserializeV1(Module& mod, Makai::Data::Value const& v) {
	MAKAILIB_DEBUGLN_FULL("Strings: ", v["strings"].toFLOWString());
	if (v.contains("strings"))
		for (auto& str: v["strings"].getArray())
			if (str.isString())
				mod.strings.pushBack(str.getString());
	if (v.contains("bins"))
		for (auto& str: v["bins"].getArray())
			if (str.isBytes())
				mod.byteValues.pushBack(str.getBytes());
	MAKAILIB_DEBUG_BLOCK_FULL {
		MAKAILIB_DEBUG_BLOCK_FULL
			for (auto& str: mod.strings)
				MAKAILIB_DEBUGLN_FULL("Text: `", str, "`");
	}
	auto const code = Makai::Pack::decompress(v["code"].getBytes()).value();
	MAKAILIB_DEBUGLN_FULL("Bytecode Section: ", code.size());
	mod.code = decltype(mod.code){ref<Instruction>(code.data()), ref<Instruction>(code.data()) + (code.size() / sizeof(Instruction))};
	if (v.contains("jumps")) {
		auto const jumps = Makai::Pack::decompress(v["jumps"].getBytes()).value();
		MAKAILIB_DEBUGLN_FULL("Jump Table Section: ", jumps.size());
		mod.jumpTable = decltype(mod.jumpTable){ref<uint64>(jumps.data()), ref<uint64>(jumps.data()) + (jumps.size() / sizeof(uint64))};
		if (mod.jumpTable.empty()) throw Error::FailedAction(
			"Failed to load file!",
			"Failed to load jump table section",
			CTL_CPP_PRETTY_SOURCE
		);
	}
	if (v.contains("rel")) {
		auto const relocations = Makai::Pack::decompress(v["rel"].getBytes()).value();
		MAKAILIB_DEBUGLN_FULL("Relocation Section: ", relocations.size());
		mod.relocations = decltype(mod.relocations){ref<uint64>(relocations.data()), ref<uint64>(relocations.data()) + (relocations.size() / sizeof(uint64))};
		if (mod.relocations.empty()) throw Error::FailedAction(
			"Failed to load file!",
			"Failed to load relocation section",
			CTL_CPP_PRETTY_SOURCE
		);
	}
	MAKAILIB_DEBUG_BLOCK_FULL {
		MAKAILIB_DEBUGLN_FULL("Instructions: ", mod.code.size());
		MAKAILIB_DEBUG_FULL("Jump Table Entries: ", mod.jumpTable.size(), " [ ");
		for (auto& jump : mod.jumpTable)
			MAKAILIB_DEBUG_FULL(jump, " ");
		MAKAILIB_DEBUGLN_FULL("]");
		MAKAILIB_DEBUG_FULL("Relocations: ", mod.relocations.size(), " [ ");
		for (auto& rel : mod.relocations)
			MAKAILIB_DEBUG_FULL(rel, " ");
		MAKAILIB_DEBUGLN_FULL("]");
	}
	if (mod.code.empty()) throw Error::FailedAction(
		"Failed to load file!",
		"Failed to load bytecode section",
		CTL_CPP_PRETTY_SOURCE
	);
	if (v.contains("sym"))
		mod.sym = Module::Symbols::deserialize(v["sym"]);
	if (v.contains("detail"))
		mod.detail = Module::Detail::deserialize(v["detail"]);
	if (v.contains("ani"))
		*mod.ani = Module::ANI::deserialize(v["ani"]);
	else mod.ani.unbind();
	mod.type = v["type"].get<Module::Type>(Module::Type::AV2_CMT_LIBRARY);
	if (v.contains("entry"))
		mod.entry = v["entry"].getUnsigned();
	if (v.contains("flags"))
		mod.flags = v["flags"].getUnsigned();
}

Module Module::deserialize(Makai::Data::Value const& v) {
	Module mod;
	if (v.contains("art"))
		mod.art		= v["art"];
	else mod.art	= ART_VER;
	if (v.contains("version"))
		mod.version		= v["version"];
	else mod.version	= Module::Version{0};
	switch (mod.art.major) {
		case 1: deserializeV1(mod, v); break;
		default: break;
	}
	return mod;
}

Makai::Data::Value Module::serialize(bool forceSymbolsToBeKept) const {
	Makai::Data::Value out;
	out["strings"]	= strings.toList<Makai::Data::Value>();
	out["bins"]		= byteValues.toList<Makai::Data::Value>();
	MAKAILIB_DEBUGLN_FULL("Binary: ", code.size());
	if (jumpTable.size())
		out["jumps"] = Makai::Pack::compress(jumpTable.toBytes()).value();
	if (relocations.size())
		out["rel"] = Makai::Pack::compress(relocations.toBytes()).value();
	out["code"]		= Makai::Pack::compress(code.toBytes()).value();
	out["art"]		= art;
	out["version"]	= version;
	out["detail"]	= detail;
	if (flags)
		out["flags"] = flags;
	if (type == Module::Type::AV2_CMT_LIBRARY or forceSymbolsToBeKept) {
		out["detail"]	= detail;
		out["sym"]		= sym;
	} else {
		auto dt = copy(detail);
		for (auto& s : dt.methods)	s.name = "";
		for (auto& s : dt.types)	s.name = "";
		dt.methods.clear();
		out["detail"]	= dt;
	}
	if (ani)
		out["ani"] = *ani;
	out["type"]	= enumcast(type);
	if (entry + 1) out["entry"] = entry;
	return out;
}

Module::ANI Module::ANI::deserialize(Makai::Data::Value const& v) {
	ANI ani;
	if (v.contains("in")) {
		auto const signals	= v["in"];
		for (auto [label, id]: signals.items())
			ani.in[label]	= id;
	}
	if (v.contains("out")) {
		auto const externs	= v["out"];
		for (auto const& e: externs.get<Data::Value::ArrayType>())
			ani.out.pushBack(e);
	}
	if (v.contains("shared"))
		ani.shared = v["shared"];
	return ani;
}

Makai::Data::Value Module::ANI::serialize() const {
	auto result = Data::Value::object();
	result["shared"]	= shared;
	result["in"]		= result.object();
	result["out"]		= result.array();
	auto& signals		= result["in"];
	auto& externs		= result["out"];
	for (auto& [name, id]: in)
		signals[name] = id;
	for (auto& name: out)
		externs[externs.size()] = name;
	return result;
}

Module::ANI::Shared Module::ANI::Shared::deserialize(Data::Value const& v) {
	Module::ANI::Shared out;
	for (auto& v: v["modules"].getArray())
		if (!v.isUndefined())
			out.modules.pushBack(v);
	for (auto& v: v["interops"].getArray())
		if (!v.isUndefined())
			out.interops.pushBack(v);
	for (auto& v: v["libraries"].getArray())
		if (!v.isUndefined())
			out.libraries.pushBack(v);
	return out;
}

Makai::Data::Value Module::ANI::Shared::serialize() const {
	auto result = Data::Value::object();
	result["modules"]	= modules.toList<Makai::Data::Value>();
	result["interops"]	= interops.toList<Makai::Data::Value>();
	result["libraries"]	= libraries.toList<Makai::Data::Value>();
	return result;
}

Module::Symbols Module::Symbols::deserialize(Makai::Data::Value const& v) {
	Module::Symbols result;
	if (v.contains("types"))
		for (auto& sym: v["types"].getArray())
			result.types.pushBack(sym);
	if (v.contains("methods"))
		for (auto& sym: v["methods"].getArray())
			result.methods.pushBack(sym);
	return result;
}

Makai::Data::Value Module::Symbols::serialize() const {
	auto result = Data::Value::object();
	result["types"]		= result.array();
	result["methods"]	= result.array();
	for (auto& type: types)
		result["types"][result["types"].size()] = type;
	for (auto& method: methods)
		result["methods"][result["methods"].size()] = method;
	return result;
}

Module::Detail Module::Detail::deserialize(Makai::Data::Value const& v) {
	Module::Detail result;
	if (v.contains("types"))
		for (auto& sym: v["types"].getArray())
			if (!sym.isUndefined())
				result.types.pushBack(sym);
	MAKAILIB_DEBUGLN_FULL("Total types: ", result.types.size());
	if (v.contains("methods"))
		for (auto& sym: v["methods"].getArray())
			if (!sym.isUndefined())
				result.methods.pushBack(sym);
	return result;
}

Makai::Data::Value Module::Detail::serialize() const {
	auto result = Data::Value::object();
	result["types"]		= result.array();
	result["methods"]	= result.array();
	for (auto& type: types)
		result["types"][result["types"].size()] = type.serialize();
	for (auto& method: methods)
		result["methods"][result["methods"].size()] = method.serialize();
	return result;
}

Makai::Data::Value Module::Method::serialize() const {
	auto result = Data::Value::object();
	result["id"] = id;
	if (name.size())
		result["name"] = name.toString();
	result["hash"] = hash;
	result["return"] = retType;
	result["args"] = argTypes.toList<Data::Value>();
	result["flags"] = bitcast<uint64>(flags);
	result["entry"] = entrypoint;
	result["size"] = size;
	result["meta"] = meta;
	return result;
}


Module::Method Module::Method::deserialize(Data::Value const& v) {
	Module::Method result;
	if (!v) return result;
	MAKAILIB_DEBUGLN_FULL("Method ", v.toFLOWString("  "));
	result.id = v["id"];
	if (v.contains("name"))
		result.name = v["name"].getString();
	result.hash = v["hash"].getUnsigned();
	result.flags = Makai::bitcast<decltype(result.flags)>(v["flags"].getUnsigned());
	result.retType = v["return"];
	result.argTypes = v["args"].getArray().toList<uint64>().filter(valueExists);
	result.entrypoint = v["entry"];
	result.size = v["size"];
	if (v.contains("meta"))
		result.meta = v["meta"];
	return result;
}

Makai::Data::Value Module::Declaration::serialize() const {
	auto result = Data::Value::object();
	result["id"]	= id;
	result["flags"]	= bitcast<uint64>(flags);
	result["hash"]	= hash;
	if (name.size())
		result["name"] = name.toString();
	if (basic)
		result["basic"] = *basic;
	if (base)
		result["base"] = *base;
	if (byteSize)
		result["bytes"] = byteSize;
	if (alignment)
		result["align"] = alignment;
	if (fields.size())
		result["fields"] = fields.toList<Data::Value>().filter(valueExists);
	if (!meta.isUndefined())
		result["meta"] = meta;
	return result;
}


Module::Declaration Module::Declaration::deserialize(Data::Value const& v) {
	Module::Declaration result;
	if (!v) return result;
	MAKAILIB_DEBUGLN_FULL("Type ", v.toFLOWString("  "));
	result.id		= v["id"].getUnsigned();
	result.flags	= Makai::bitcast<decltype(result.flags)>(v["flags"].getUnsigned());
	result.hash		= v["hash"].getUnsigned();
	if (v.contains("name"))
		result.name = v["name"].getString();
	if (v.contains("basic"))
		result.basic = Cast::as<BasicType>(v["basic"].getUnsigned());
	if (v.contains("base"))
		result.base = v["base"].getUnsigned();
	if (v.contains("bytes"))
		result.byteSize = v["bytes"];
	if (v.contains("align"))
		result.alignment = v["align"];
	if (v.contains("meta"))
		result.meta = v["meta"];
	if (v.contains("fields"))
		for (auto& field: v["fields"].getArray())
			if (!field.isUndefined())
				result.fields.pushBack(field.getUnsigned());
	return result;
}
