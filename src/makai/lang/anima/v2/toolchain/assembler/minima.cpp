#include "minima.hpp"

using namespace Makai::Anima::V2::Core;

using namespace Makai::Anima::V2::Toolchain::Assembler;

using Context = Minima::Context;

using Type = Context::Tokenizer::Token::Type;
using enum Type;

using enum ValueLocation::Source;

static Makai::String cleanPath(Makai::String const& path) {
	return Makai::Regex::replace(path, "\\/\\/+", "\\/");
}

uint64 Context::addStringLiteral(String const& str) {
	auto const strID = program.strings.find(str);
	if (strID != -1) return strID;
	program.strings.pushBack(str);
	return program.strings.size() - 1;
}

uint64 Context::addByteLiteral(Bytes<> const& str) {
	auto const strID = program.byteValues.find(str);
	if (strID != -1) return strID;
	program.byteValues.pushBack(str);
	return program.byteValues.size() - 1;
}

uint64 Context::addByteLiteralFromBase64String(String const& str) {
	return addByteLiteral(
		Makai::Convert::fromBase<
			Makai::Convert::Base::CB_BASE64
		>(
			str
		)
	);
}

uint64 Context::addFFILibrary(String const& lib) {
	auto const strID = program.ani->shared.ffi.find(lib);
	if (strID != -1) return strID;
	program.ani->shared.ffi.pushBack(lib);
	return program.ani->shared.ffi.size() - 1;
}

Makai::String Context::fullModulePath() const {
	String path = "";
	for (auto& module: moduleStack)
		path += "/" + module;
	return cleanPath(path);
}

void Context::addMethod(Makai::String const& name, Instance<Method> const& method) {
	if (methods.contains(name))
		error("Method with this name already exists!");
	auto const fullID = name + "@" + method->name;
	moduleMethods[fullID] = method;
	methods[name] = new Reference{.name = fullID};
	if (!(method->flags.isExternal)) {
		method->jump = name + "/entry";
		method->hash = hash(name);
	}
	method->id = program.detail.methods.size();
	program.detail.methods.pushBack(*method);
	program.sym.methods.pushBack({nullptr, method->id});
}

void Context::addType(Makai::String const& name, Instance<Declaration> const& type) {
	if (types.contains(name))
		error("Type with this name already exists!");
	auto const fullID = type->name;
	moduleTypes[fullID] = type;
	types[name] = new Reference{.name = fullID};
	type->id = program.detail.types.size();
	program.detail.types.pushBack(*type);
	program.sym.types.pushBack({nullptr, type->id});
}

void Context::addExternalMethod(Makai::String const& module, Makai::String const& name, Instance<Method> const& method) {
	if (method->local) return;
	if (methods.contains(name))
		error("Method with this name already exists!");
	auto const fullID = module + "@" + method->name;
	auto const refID = cleanPath(module + "/" + name);
	externalMethods[fullID] = method;
	methods[refID] = new Reference{module, fullID};
	method->hash = hash(name);
	method->id = program.detail.methods.size();
	program.detail.methods.pushBack(*method);
	uint64 moduleID = program.ani->shared.modules.find(module);
	if (moduleID == Makai::Limit::MAX<uint64>)
		moduleID = program.ani->shared.modules.size();
	program.sym.methods.pushBack({moduleID, method->id});
}

void Context::addExternalType(Makai::String const& module, Makai::String const& name, Instance<Declaration> const& type) {
	if (methods.contains(name))
		error("Type with this name already exists!");
	auto const fullID = module + "@" + type->name;
	auto const refID = cleanPath(module + "/" + name);
	externalTypes[fullID] = type;
	methods[refID] = new Reference{module, fullID};
	type->id = program.detail.methods.size();
	program.detail.types.pushBack(*type);
	uint64 moduleID = program.ani->shared.modules.find(module);
	if (moduleID == Makai::Limit::MAX<uint64>)
		moduleID = program.ani->shared.modules.size();
	program.sym.methods.pushBack({moduleID, type->id});
}

Makai::Instance<Context::Method> Context::getMethod(Makai::String const& name) {
	if (!methods.contains(name))
		error("No methods with this name exist!");
	auto& method = methods[name];
	if (method->module.empty())
		return moduleMethods[method->name];
	return externalMethods[method->name];
}

Makai::Instance<Context::Declaration> Context::getType(Makai::String const& name) {
	if (!types.contains(name))
		error("No types with this name exist!");
	auto& type = types[name];
	if (type->module.empty())
		return moduleTypes[type->name];
	return externalTypes[type->name];
}

Makai::Instance<Context::Method> Context::getMethodByID(uint64 const& id) {
	if (id < program.sym.methods.size())
		return getMethod(program.detail.methods[program.sym.methods[id].id].name);
	error("Method with the given ID does not exist!");
}

Makai::Instance<Context::Declaration> Context::getTypeByID(uint64 const& id) {
	if (id < program.sym.types.size())
		return getType(program.detail.types[program.sym.types[id].id].name);
	error("Type with the given ID does not exist!");
}

usize Context::add(uint64 const value) {
	program.code.pushBack(Makai::Cast::bit<Core::Instruction>(value));
	return program.code.size()-1;
}

usize Context::add(OpCode const opcode, uint32 const type) {
	program.code.pushBack(Core::Instruction{opcode, type});
	return program.code.size()-1;
}

usize Context::update(usize const inst, uint32 const type) {
	program.code[inst].type = type;
	return inst;
}

uint64 Context::addGlobal(String const& name) {
	program.strings.pushBack(name);
	return program.strings.size()-1;
}

void Context::addJumpTarget(String const& name, Context::JumpMode const mode) {
	if (name.empty())
		error("Missing jump target name!");
	if (mode == JumpMode::AV2_JM_TABLE_INDEX) {
		program.relocations.pushBack(program.code.size());
		if (hasJumpTarget(name)) {
			MAKAILIB_DEBUGLN_FULL("*********************** :::: Jump to: [ ", name, " -> ", jumps[name], " ]");
			add(jumps[name]);
			return;
		}
	}
	MAKAILIB_DEBUGLN_FULL("*********************** ++++ New jump for: [ ", name, " @ ", program.code.size(), " ]");
	jumpsToMap[name].pushBack({program.code.size(), mode});
	add(0);
}

uint64 Context::getJumpTarget(String const& name) {
	return hasJumpTarget(name) ? jumps[name] : 0;
}

bool Context::hasJumpTarget(String const& name) {
	return jumps.contains(name);
}

void Context::addStringAlias(String const& name, uint64 const& val) {
	if (name.empty())
		error("Missing string alias name!");
	stringAliases[name] = val;
}

bool Context::hasStringAlias(String const& name) {
	if (name.empty()) return false;
	return stringAliases.contains(name);
}

uint64 Context::getStringAlias(String const& name) {
	if (name.empty())
		error("Missing string alias name!");
	if (!hasStringAlias(name))
		error("String alias does not exist!");
	return stringAliases[name];
}

void Context::addByteAlias(String const& name, uint64 const& val) {
	if (name.empty())
		error("Missing byte alias name!");
	byteAliases[name] = val;
}

bool Context::hasByteAlias(String const& name) {
	if (name.empty()) return false;
	return byteAliases.contains(name);
}

uint64 Context::getByteAlias(String const& name) {
	if (name.empty())
		error("Missing byte alias name!");
	if (!hasByteAlias(name))
		error("Byte alias does not exist!");
	return byteAliases[name];
}

void Context::finalize() {
	auto unmapped = jumpsToMap.keys();
	MAKAILIB_DEBUGLN_FULL("Unmapped jump count: ", jumpsToMap.size());
	for (auto& label: unmapped) {
		if (label.empty())
			error("Somehow, jump target is empty!");
		MAKAILIB_DEBUGLN_FULL("Mapping '", label, "'...");
		if (jumps.contains(label)) {
			auto const toLocID = jumps[label];
			auto const toLoc = bitcast<Instruction>(toLocID);
			MAKAILIB_DEBUGLN_FULL("To table ID [", jumps[label], "]");
			for (auto& location: jumpsToMap[label]) {
				switch (location.mode) {
					case (JumpMode::AV2_JM_TABLE_INDEX): program.code[location.at]	= toLoc; break;
					case (JumpMode::AV2_JM_ABSOLUTE): program.code[location.at]	= bitcast<Instruction>(program.jumpTable[toLocID]); break;
					case (JumpMode::AV2_JM_RELATIVE): {
						auto const to = program.jumpTable[toLocID];
						auto const target = Cast::as<int64>(to) - Cast::as<int64>(location.at);
						MAKAILIB_DEBUGLN_FULL("Target offset: ", target);
						program.code[location.at] = bitcast<Instruction>(target); break;
					}
				}
			}
			jumpsToMap[label].clear();
		}
	}
	for (auto& [name, index]: jumps) {
		MAKAILIB_DEBUGLN_FULL("Map : [ ", name, " -> ", index, " ]");
	}
	unmapped.clear();
	for (auto& [name, jumps]: jumpsToMap)
		if (jumps.size())
			unmapped.pushBack(name);
	if (unmapped.size())
		error("Some jump targets do not exist!\nTargets:\n[" + unmapped.join("]\n[") + "]");
	if (entry.size() && jumps.contains(entry))
		program.entry = jumps[entry];
	else if (entry.size()) error("Missing entry location!");
}

static Makai::String resolvePath(Context& context, bool absolute = false, Type const pathSeparator = Type{'.'}) {
	if (context.has(pathSeparator)) {
		absolute = true;
		context.expectNext(LTS_TT_IDENTIFIER, "namespace/symbol name");
	}
	Makai::String result = context.get(LTS_TT_IDENTIFIER, "namespace/symbol name").getString();
	while(context.peek().type == Type{'.'}) {
		result +=
			"/" + context
				.expectNext(Type{'.'})
				.getNext(LTS_TT_IDENTIFIER, "namespace/symbol name")
				.getString()
		;
	}
	if (absolute)
		result = context.fullModulePath() + result;
	return cleanPath(result);
}

struct Location {
	ValueLocation			source;
	Makai::Nullable<uint64>	id		= null;
	Makai::Nullable<uint64>	type	= null;

	constexpr bool hasID() const {
		return id.exists();
	}

	constexpr void addID(Context& context) const {
		if (hasID()) context.add(id.value());
	}

	constexpr bool hasType() const {
		return id.exists();
	}

	constexpr void addType(Context& context) const {
		if (hasID()) context.add(id.value());
	}
};

static ValueLocation::ForObject::Transfer getLoadType(Context& context) {
	ValueLocation::ForObject::Transfer load = {};
	if (context.has(LTS_TT_IDENTIFIER)) {
		auto const id = context.value().getString();
		if (id == "reference" || id == "ref")
			load = ValueLocation::ForObject::Transfer::AV2_VL_OT_REF;
		else if (id == "move")
			load = ValueLocation::ForObject::Transfer::AV2_VL_OT_MOVE;
		else if (id == "value" || id == "val")
			load = ValueLocation::ForObject::Transfer::AV2_VL_OT_COPY;
	}
	return load;
}

static Makai::Data::Value processConstant(Context& context) {
	switch (context.type()) {
		case LTS_TT_IDENTIFIER: {
			if (context.token().text == "true")		return true;
			if (context.token().text == "false")	return false;
			if (context.token().text == "nil")		return null;
			context.error("Invalid constant!");
		}
		case LTS_TT_SINGLE_QUOTE_STRING:
		case LTS_TT_DOUBLE_QUOTE_STRING:
		case LTS_TT_BACKTICK_STRING:
		case LTS_TT_FR_SINGLE_QUOTE_STRING:
		case LTS_TT_FR_DOUBLE_QUOTE_STRING:
		case LTS_TT_JP_SINGLE_QUOTE_STRING:
		case LTS_TT_INTEGER:
		case LTS_TT_REAL:
		case LTS_TT_JP_DOUBLE_QUOTE_STRING: return context.value().isInteger() ? Makai::Data::Value(context.value().getUnsigned()) : context.value();
		case LTS_TT_PLUS:
		case LTS_TT_MINUS: {
			context.next();
			auto const val = processConstant(context);
			if (!val.isNumber())
				context.error("Expected number here!");
			if (val.isBoolean()) return (context.type() == LTS_TT_MINUS) ? !val.getBoolean() : val.getBoolean();
			if (val.isInteger()) return (context.type() == LTS_TT_MINUS) ? -val.getSigned() : val.getSigned();
			if (val.isNumber()) return (context.type() == LTS_TT_MINUS) ? -val.getReal() : val.getReal();
		}
		default: break;
	}
	context.error("Invalid constant!");
}

static Location getStack(Context& context) {
	Location loc;
	context
		.next()
		.expect(Type{'['})
	;
	context.next();
	bool backshots = false;
	while (
		context.has(Type{'-'})
	||	context.has(Type{'+'})
	) {
		if (context.has(Type{'-'}))
			backshots = !backshots;
		context.next();
	}
	loc.id = context.get(LTS_TT_INTEGER, "stack index").getUnsigned();
	loc.source.desc.source = (
		backshots
	?	ValueLocation::Source::AV2_VLS_STACK_OFFSET
	:	ValueLocation::Source::AV2_VLS_STACK
	);
	context.expectNext(Type{']'});
	return loc;
}

static Location getStackTop(Context& context) {
	Location loc;
	loc.source.desc.source = ValueLocation::Source::AV2_VLS_STACK_OFFSET;
	loc.id = uint64(0);
	return loc;
}

static Location getLocal(Context& context) {
	auto const localID =
		context
			.expectNext(Type{'['})
			.getNext(LTS_TT_INTEGER, "local stack ID")
			.getUnsigned()
	;
	context.expectNext(Type{']'});
	return {
		ValueLocation::fromSource(AV2_VLS_LOCAL),
		localID
	};
}

static Location getExtern(Context& context) {
	context.next();
	uint64 externID = 0;
	switch (context.type()) {
		case LTS_TT_IDENTIFIER:
		case LTS_TT_SINGLE_QUOTE_STRING:
		case LTS_TT_DOUBLE_QUOTE_STRING:
			externID = context.addStringLiteral(context.value().getString());
		break;
		default: context.error("Expected external location name here!");
	}
	return {ValueLocation::fromSource(AV2_VLS_EXTERNAL), externID};
}

static Location getGlobal(Context& context) {
	auto const name = resolvePath(context);
	uint64 globalID = context.addGlobal(name);
	return {
		ValueLocation::fromSource(AV2_VLS_GLOBAL),
		globalID
	};
}

static uint8 getIntWidth(Context& context) {
	auto const id = context.getNext(LTS_TT_IDENTIFIER, "int type").getString();
	if (id == "i8")
		return 0 << 1;
	else if (id == "i16")
		return 1 << 1;
	else if (id == "i32")
		return 2 << 1;
	else if (id == "i64")
		return 3 << 1;
	else if (id == "u8")
		return 4 << 1;
	else if (id == "u16")
		return 5 << 1;
	else if (id == "u32")
		return 6 << 1;
	else if (id == "u64")
		return 7 << 1;
	else {
		context.pad();
		return 7 << 1;
	}
}

static uint8 getRealWidth(Context& context) {
	auto const id = context.getNext(LTS_TT_IDENTIFIER, "real type").getString();
	if (id == "f32")
		return 0 << 2;
	else if (id == "f64")
		return 1 << 2;
	else if (id == "f128")
		return 2 << 2;
	else {
		context.pad();
		return 1 << 2;
	}
}

static Location getConstantLocation(Context& context) {
	auto type = context.type();
	bool isNumber = false;
	bool negated = false;
	while (
		type == Type{'+'}
	||	type == Type{'-'}
	) {
		isNumber = true;
		if (type == Type{'-'})
			negated = !negated;
		type = context.next().type();
	}
	Location loc {.source = ValueLocation::fromSource(AV2_VLS_STRING)};
	if (isNumber) {
		switch (context.type()) {
			case LTS_TT_INTEGER:
				loc.id = context.value().getSigned() * (negated ? -1 : +1);
				loc.source.desc.source = ValueLocation::Source::AV2_VLS_INT;
				if (context.peek().type == LTS_TT_IDENTIFIER && context.peek().text[0] == Makai::UTF::U8Char{'i'})
					loc.source.desc.modifiers = getIntWidth(context);
				else loc.source.forInt.size = ValueLocation::ForInteger::Size::AV2_VL_IS_64_BIT;
			break;
			case LTS_TT_REAL:
				loc.id = Makai::Cast::bit<uint64>(context.value().getReal() * (negated ? -1 : +1));
				loc.source.desc.source = ValueLocation::Source::AV2_VLS_INT;
				if (context.peek().type == LTS_TT_IDENTIFIER && context.peek().text[0] == Makai::UTF::U8Char{'f'})
					loc.source.desc.modifiers = getRealWidth(context);
				else loc.source.forReal.size = ValueLocation::ForReal::Size::AV2_VL_RS_64_BIT;
			break;
			default: context.error("Expected number here!");
		}
		return loc;
	} else {
		switch (context.type()) {
			case LTS_TT_SINGLE_QUOTE_STRING:
			case LTS_TT_DOUBLE_QUOTE_STRING:
			case LTS_TT_BACKTICK_STRING:
			case LTS_TT_FR_SINGLE_QUOTE_STRING:
			case LTS_TT_FR_DOUBLE_QUOTE_STRING:
			case LTS_TT_JP_SINGLE_QUOTE_STRING:
			case LTS_TT_JP_DOUBLE_QUOTE_STRING:
				MAKAILIB_DEBUGLN_FULL("STRING");
				loc.source.forString.source = AV2_VLS_STRING;
				loc.id = context.addStringLiteral(context.value().getString());
			break;
			case LTS_TT_INTEGER:
				loc.id = context.value().getUnsigned();
				loc.source.forInt.source = AV2_VLS_INT;
				loc.source.forInt.isUnsigned = true;
				if (context.peek().type == LTS_TT_IDENTIFIER && (
					context.peek().text[0] == Makai::UTF::U8Char{'u'}
				or	context.peek().text[0] == Makai::UTF::U8Char{'i'}
				))
					loc.source.desc.modifiers = getIntWidth(context);
				else loc.source.forInt.size = ValueLocation::ForInteger::Size::AV2_VL_IS_64_BIT;
			break;
			case LTS_TT_REAL:
				loc.id = Makai::Cast::bit<uint64>(context.value().getReal());
				loc.source.forReal.source = AV2_VLS_REAL;
				if (context.peek().type == LTS_TT_IDENTIFIER && context.peek().text[0] == Makai::UTF::U8Char{'f'})
					loc.source.desc.modifiers = getRealWidth(context);
				else loc.source.forReal.size = ValueLocation::ForReal::Size::AV2_VL_RS_64_BIT;
			break;
			default: context.error("Invalid constant!");
		}
		return loc;
	}
	context.error("Invalid constant!");
}

static Location getStringAliasLocation(Context& context) {
	Location loc;
	context.next();
	auto const current = resolvePath(context);
	if (!context.hasStringAlias(current))
		context.error("String alias has not been declared yet!");
	loc.source.forString.source = AV2_VLS_STRING;
	loc.id = context.getStringAlias(current);
	return loc;
}

static Location getByteAliasLocation(Context& context) {
	Location loc;
	context.next();
	auto const current = resolvePath(context);
	if (!context.hasByteAlias(current))
		context.error("Byte alias has not been declared yet!");
	loc.source.forBytes.source = AV2_VLS_BYTES;
	loc.id = context.getByteAlias(current);
	return loc;
}

static Location getNamedConstantLocation(Context& context) {
	Location loc;
	auto const ct = context.getNext(LTS_TT_IDENTIFIER, "constant type").getString();
	context.expectNext(LTS_TT_COLON);
	if (ct == "str")
		return getStringAliasLocation(context);
	else if (ct == "bin")
		return getByteAliasLocation(context);
	else context.error("Unsupported constant!");
}

static Location getBytes(Context& context) {
	Location loc;
	context.next();
	switch (context.type()) {
		case LTS_TT_SINGLE_QUOTE_STRING:
		case LTS_TT_DOUBLE_QUOTE_STRING:
		case LTS_TT_BACKTICK_STRING:
		case LTS_TT_FR_SINGLE_QUOTE_STRING:
		case LTS_TT_FR_DOUBLE_QUOTE_STRING:
		case LTS_TT_JP_SINGLE_QUOTE_STRING:
		case LTS_TT_JP_DOUBLE_QUOTE_STRING: {
			loc.source.forBytes.source = AV2_VLS_BYTES;
			loc.id = context.addByteLiteralFromBase64String(context.value().getString());
		} break;
		default: context.error("Expected base64-string here!");
	}
	if (context.peek().text == "as") {
		context.next().next();
		auto const path = resolvePath(context);
		auto const type = context.getType(path);
		loc.source.forBytes.treatAsType = true;
		loc.type = type->id;
	}
	return loc;
}

static Location getLabelLocation(Context& context) {
	context.next();
	auto const current = resolvePath(context);
	if (!context.hasJumpTarget(current))
		context.error("Label has not been declared yet!");
	return {
		ValueLocation{
			.forInt = {
				.source = AV2_VLS_INT,
				.isUnsigned = true,
				.size = ValueLocation::ForInteger::Size::AV2_VL_IS_64_BIT
			}
		}, context.getJumpTarget(current)
	};
}

static Location getDataLocation(Context& context) {
	Location loc;
	bool hasLoadType = false;
	ValueLocation::ForObject::Transfer loadType = ValueLocation::ForObject::Transfer::AV2_VL_OT_COPY;
	MAKAILIB_DEBUGLN_FULL("Getting move type...");
	while (context.has(LTS_TT_IDENTIFIER)) {
		auto const lt = context.value().getString();
		if (
			lt == "move"
		||	lt == "ref"
		||	lt == "val"
		||	lt == "reference"
		||	lt == "value"
		) {
			MAKAILIB_DEBUGLN_FULL("Has move!");
			if (!hasLoadType) {
				hasLoadType = true;
				loadType = getLoadType(context);
			}
			context.next();
			continue;
		} else break;
	}
	MAKAILIB_DEBUGLN_FULL("Move type: ", Makai::Cast::as<uint64>(loadType));
	MAKAILIB_DEBUGLN_FULL("Getting location...");
	switch (context.type()) {
		case LTS_TT_IDENTIFIER: {
			auto const id = context.value().getString();
			if (id == "local" || id == "arg")			loc = getLocal(context);
			else if (id == "placeof")					loc = getLabelLocation(context);
			else if (id == "stack")						loc = getStack(context);
			else if (id == "global" || id == "g")		loc = getGlobal(context);
			else if (id == "external" || id == "out")	loc = getExtern(context);
			else if (id == "top")						loc = getStackTop(context);
			else if (id == "false")						loc = Location{ValueLocation{.forBool = {.source = AV2_VLS_BOOL, .flag = false}}, null};
			else if (id == "true")						loc = Location{ValueLocation{.forBool = {.source = AV2_VLS_BOOL, .flag = true}}, null};
			else if (id == "null" || id == "nil")		loc = Location{ValueLocation{.forVoidOrNull = {.source = AV2_VLS_NULL}}, null};
			else if (id == "bin")						loc = getBytes(context);
			else context.error("Invalid data source!");
		} break;
		case Type{'&'}:
			loc = getLabelLocation(context);
		break;
		case Type{':'}:
			loc = getExtern(context);
		break;
		case Type{'$'}:
			loc = getGlobal(context);
		break;
		case Type{'.'}:
			loc = getLocal(context);
		break;
		case Type{'#'}:
			loc = getNamedConstantLocation(context);
		break;
		case Type{'+'}:
		case Type{'-'}:
		case LTS_TT_SINGLE_QUOTE_STRING:
		case LTS_TT_DOUBLE_QUOTE_STRING:
		case LTS_TT_BACKTICK_STRING:
		case LTS_TT_FR_SINGLE_QUOTE_STRING:
		case LTS_TT_FR_DOUBLE_QUOTE_STRING:
		case LTS_TT_JP_SINGLE_QUOTE_STRING:
		case LTS_TT_JP_DOUBLE_QUOTE_STRING:
		case LTS_TT_INTEGER:
		case LTS_TT_REAL:
			loc = getConstantLocation(context);
		break;
		default: context.error("Invalid data source!");
	}
	if (hasLoadType && loc.source.desc.source > AV2_VLS_STRING)
		loc.source.forObject.transfer = loadType;
	auto const iloc = Makai::Cast::as<uint64>(Makai::enumcast(loc.source.desc.source));
	MAKAILIB_DEBUGLN_FULL("Data Location: ", iloc, " (", Makai::Format::pad(
		Makai::String::fromNumber<uint8>(iloc, 2, false),
		'0',
		8
	), ")");
	return loc;
}

static void doConditionalJump(Context& context, bool dynamic = false) {
	context.next();
	auto const mode = dynamic ? JumpMode::AV2_JM_TABLE_INDEX : context.globalJumpMode;
	Instruction::Leap leap{.dyn = dynamic, .mode = mode};
	if (context.token().text == "not") {
		context.next();
		leap.invert = true;
	}
	switch (context.type()) {
		case LTS_TT_IDENTIFIER: {
			auto const id = context.value().getString();
			if (id == "zero" || id == "z")			leap.type = Instruction::Leap::Type::AV2_ILT_IF_ZERO;
			else if (id == "nonzero" || id == "nz")	leap.type = Instruction::Leap::Type::AV2_ILT_IF_NOT_ZERO;
			else if (id == "negative" || id == "n")	leap.type = Instruction::Leap::Type::AV2_ILT_IF_NEGATIVE;
			else if (id == "positive" || id == "p")	leap.type = Instruction::Leap::Type::AV2_ILT_IF_POSITIVE;
			else if (id == "true" || id == "t")		leap.type = Instruction::Leap::Type::AV2_ILT_IF_TRUTHY;
			else if (id == "false" || id == "f")	leap.type = Instruction::Leap::Type::AV2_ILT_IF_FALSY;
			else if (id == "null" || id == "nx")	leap.type = Instruction::Leap::Type::AV2_ILT_IF_NULL_OR_VOID;
			else if (id == "exists" || id == "x")	leap.type = Instruction::Leap::Type::AV2_ILT_IF_EXISTS;
		} break;
		default: context.error("Invalid condition!");
	}
	context.add(Instruction::Name::AV2_IN_JUMP, leap);
	if (!dynamic) {
		context.expectNext(LTS_TT_IDENTIFIER, "jump target");
		context.addJumpTarget(resolvePath(context), context.globalJumpMode);
	}
}

static void doJump(Context& context, bool dynamic = false) {
	if (context.peek().text == "if") {
		context.next();
		doConditionalJump(context, dynamic);
	} else {
		auto const mode = dynamic ? Context::JumpMode::AV2_JM_TABLE_INDEX : context.globalJumpMode;
		context.add(
			Instruction::Name::AV2_IN_JUMP,
			Instruction::Leap{
				Instruction::Leap::Type::AV2_ILT_UNCONDITIONAL,
				dynamic,
				mode
			}
		);
		if (!dynamic) {
			context.expectNext(LTS_TT_IDENTIFIER, "jump target");
			context.addJumpTarget(resolvePath(context), mode);
		}
	}
}

static void doCall(Context& context, bool dynamic = false) {
	Instruction::Invocation invoke {.dynamic = dynamic};
	if (!dynamic) {
		context.next();
		auto id = resolvePath(context);
		if (!context.methods.contains(id))
			context.error("Method with this name does not exist!");
		auto const m = context.getMethod(id);
		invoke.external	= m->flags.isExternal;
		invoke.optional	= m->flags.isOptional;
		invoke.ffi		= m->flags.isFFI;
		invoke.noResult	= context.getTypeByID(m->retType)->flags.hasNoResult;
		MAKAILIB_DEBUGLN_FULL("_______________________ Call entry: ", m->jump);
		context.add(
			Instruction::Name::AV2_IN_CALL,
			invoke
		);
		if (invoke.ffi) {
			context.addStringLiteral(m->outName);
			context.addFFILibrary(m->ffiLibName);
			uint64 argcAndName = m->argTypes.size() << 32;
			argcAndName |= Makai::Cast::as<uint16>(*(context.getTypeByID(m->retType)->basic)) << 24;
			context.add(argcAndName);
		}
		else if (invoke.external) context.add(m->hash);
		else context.addJumpTarget(m->jump, Context::JumpMode::AV2_JM_TABLE_INDEX);
	} else {
		context.add(
			Instruction::Name::AV2_IN_CALL,
			invoke
		);
	}
}

static void doNoOp(Context& context) {
	context.add(
		Instruction::Name::AV2_IN_NO_OP,
		Makai::Cast::as<uint32>(context.value().getString() == "next")
	);
}

static void doStackSwap(Context& context) {
	context.add(Instruction::Name::AV2_IN_STACK_SWAP);
}

static void doStackFlush(Context& context) {
	context.add(Instruction::Name::AV2_IN_STACK_FLUSH);
}

static void doStackPush(Context& context) {
	context.next();
	auto const src = getDataLocation(context);
	context.add(
		Instruction::Name::AV2_IN_STACK_PUSH,
		Instruction::StackPush{src.source}
	);
	src.addID(context);
	src.addType(context);
}

static void doStackPop(Context& context) {
	context.add(Instruction::Name::AV2_IN_STACK_POP);
}

static void doStackBlit(Context& context) {
	Instruction::Blitting blit {.type = Instruction::Blitting::Type::AV2_IBT_COPY};
	if (
		context.peek().text == "ref"
	or	context.peek().text == "move"
	) {
		blit.type = context.peek().text == "ref" ? Instruction::Blitting::Type::AV2_IBT_REFERENCE : Instruction::Blitting::Type::AV2_IBT_MOVE;
		context.next();
	}
	auto const count = context.getNext(LTS_TT_INTEGER).getUnsigned();
	if (context.peek().type == LTS_TT_OPEN_BRACKET) {
		context.next();
		blit.offset = context.getNext(LTS_TT_INTEGER).getUnsigned();
		context.expectNext(LTS_TT_CLOSE_BRACKET);
	}
	context.expectNext(LTS_TT_LITTLE_ARROW);
	auto const src = context.getNext(LTS_TT_IDENTIFIER, "blit source").getString();
	if (src == "local" || src == "l")
		blit.fromGlobal = true;
	else if (src == "global" || src == "g")
		blit.fromGlobal = false;
	else context.error("Invalid blit source!");
	context.add(
		Instruction::Name::AV2_IN_STACK_BLIT,
		blit
	);
	context.add(count);
}

static void doStackGrow(Context& context) {
	auto const count = context.getNext(LTS_TT_INTEGER).getUnsigned();
	context.add(Instruction::Name::AV2_IN_STACK_GROW, count);
}

static void doReturn(Context& context) {
	context.add(Instruction::Name::AV2_IN_RETURN);
}

static void doStackClear(Context& context) {
	Instruction::StackClear clear;
	clear.count = context.getNext(LTS_TT_INTEGER).getUnsigned();
	if (context.peek().type == LTS_TT_OPEN_BRACKET) {
		clear.offset =
			context
				.expectNext(LTS_TT_OPEN_BRACKET)
				.getNext(LTS_TT_INTEGER)
				.getUnsigned()
		;
		context.expectNext(LTS_TT_CLOSE_BRACKET);
	}
	if (clear.count < 1) return;
	context.add(Instruction::Name::AV2_IN_STACK_CLEAR, clear);
}

static void doField(Context& context, bool const setter, bool const dyn = false) {
	Makai::Nullable<uint64> field;
	Instruction::Field f = {.dynamic = dyn};
	context.add(
		setter
	?	Instruction::Name::AV2_IN_FIELD_SET
	:	Instruction::Name::AV2_IN_FIELD_GET,
		f
	);
	if (!dyn) {
		context.add(
			context
				.expectNext(Type{'['})
				.getNext(LTS_TT_INTEGER, "field ID")
				.getUnsigned()
		);
		context.expectNext(Type{']'});
	}
}

static void doSizeOf(Context& context, bool const inBytes = false) {
	context.add(
		Instruction::Name::AV2_IN_SIZEOF,
		inBytes
	);
}

static void doTypeGet(Context& context) {
	context.add(Instruction::Name::AV2_IN_TYPEOF);
}


static void doTypeCheck(Context& context, bool const dynamic = false) {
	if (!dynamic) {
		context.next();
		auto const type = resolvePath(context);
		if (context.types.contains(type)) {
			context.add(Instruction::Name::AV2_IN_CHECK, Instruction::Checking{.dynamic = dynamic});
			context.add(context.getType(type)->id);
		} else context.error("Type with name [" + type + "] does not exist!");
	} else {
		context.add(
			Instruction::Name::AV2_IN_CHECK,
			Instruction::Checking{.dynamic = dynamic}
		);
	}
}

static void doHalt(Context& context, bool const error = false) {
	context.add(
		Instruction::Name::AV2_IN_HALT,
		Instruction::Stop{
			error
		?	Instruction::Stop::Mode::AV2_ISM_ERROR
		:	Instruction::Stop::Mode::AV2_ISM_NORMAL
		}
	);
}

static void doScopeEnter(Context& context) {
	if (context.token().text == "begin") {
		context.add(
			Instruction::Name::AV2_IN_SCOPE_ENTER,
			-1
		);
	} else {
		auto const count = context.getNext(LTS_TT_INTEGER, "scope-local stack size");
		context.add(
			Instruction::Name::AV2_IN_SCOPE_ENTER,
			count
		);
	}
	if (
		context.peek().text == "end"
	or	context.peek().text == "exit"
	) {
		context.next();
		context.program.code.popBack();
	}
}

static void doScopeExit(Context& context) {
	context.add(Instruction::Name::AV2_IN_SCOPE_EXIT);
}

static void doScopeBind(Context& context) {
	auto const transfer = context.getNext(LTS_TT_IDENTIFIER, "transfer mode").getString();
	auto const count = context.getNext(LTS_TT_INTEGER, "bind count").getUnsigned();
	context.expectNext(Type{'['});
	auto const src = context.getNext(LTS_TT_INTEGER, "global stack top offset").get<uint16>();
	context.expectNext(LTS_TT_LITTLE_ARROW);
	auto const dst = context.getNext(LTS_TT_INTEGER, "local stack bottom offset").get<uint16>();
	context.expectNext(Type{']'});
	if (count < 1) return;
	context.add(
		Instruction::Name::AV2_IN_SCOPE_BIND,
		Instruction::Binding {
			src,
			dst,
			transfer == "copy"
		}
	);
	context.add(count);
}

static void doScopeBring(Context& context) {
	auto const transfer = context.getNext(LTS_TT_IDENTIFIER, "transfer mode").getString();
	auto const count = context.getNext(LTS_TT_INTEGER, "bind count").getUnsigned();
	context.expectNext(Type{'['});
	auto const src = context.getNext(LTS_TT_INTEGER, "source scope").getUnsigned();
	auto const offset = context.expectNext(Type{'['}).getNext(LTS_TT_INTEGER, "source local stack bottom offset").get<uint16>();
	context.expectNext(Type{']'}).expectNext(LTS_TT_LITTLE_ARROW);
	auto const dst = context.getNext(LTS_TT_INTEGER, "source local stack bottom offset").get<uint16>();
	context.expectNext(Type{']'});
	if (count < 1) return;
	context.add(
		Instruction::Name::AV2_IN_SCOPE_BRING,
		Instruction::Binding {
			offset,
			dst,
			transfer == "copy"
		}
	);
	context.add(src);
	context.add(count);
}

static void doScopeKeep(Context& context) {
	context.add(Instruction::Name::AV2_IN_SCOPE_KEEP);
}

static void doScopeDeclare(Context& context) {
	auto const count = context.getNext(LTS_TT_INTEGER, "declaration count").getUnsigned();
	if (count < 1) return;
	context.add(Instruction::Name::AV2_IN_SCOPE_DECLARE, count);
}

static void doCopy(Context& context) {
	context.next();
	auto const src = getDataLocation(context);
	context.expectNext(LTS_TT_LITTLE_ARROW).next();
	auto const dst = getDataLocation(context);
	if (dst.source.desc.source < ValueLocation::Source::AV2_VLS_STACK)
		context.error("Cannot copy to constant location!");
	Instruction::Transfer tf {
		src.source,
		dst.source
	};
	context.add(
		Instruction::Name::AV2_IN_COPY,
		tf
	);
	src.addID(context);
	src.addType(context);
	dst.addID(context);
}

static void doContext(Context& context, bool immediate = false) {
	auto const mode = context.get(LTS_TT_IDENTIFIER, "context").getString();
	Instruction::Context ctx{.immediate = immediate};
	if (mode == "loose")		ctx.mode = ContextMode::AV2_CM_LOOSE;
	else if (mode == "strict")	ctx.mode = ContextMode::AV2_CM_STRICT;
	else context.error("Invalid context!");
	context.add(
		Instruction::Name::AV2_IN_MODE,
		ctx
	);
}

static void doOperation(Context& context) {
	Instruction::Operation bop;
	bop.count = 1;
	auto const op = context.getNext(LTS_TT_IDENTIFIER, "unary operation name").getString();
	Makai::Data::Value value;
	if (op == "add")		bop.op = Operator::AV2_BOP_ADD;
	else if (op == "sub")	bop.op = Operator::AV2_BOP_SUB;
	else if (op == "mul")	bop.op = Operator::AV2_BOP_MUL;
	else if (op == "div")	bop.op = Operator::AV2_BOP_DIV;
	else if (op == "mod")	bop.op = Operator::AV2_BOP_REM;
	else if (op == "land")	bop.op = Operator::AV2_BOP_LOGIC_AND;
	else if (op == "lor")	bop.op = Operator::AV2_BOP_LOGIC_OR;
	else if (op == "lxor")	bop.op = Operator::AV2_BOP_LOGIC_XOR;
	else if (op == "band")	bop.op = Operator::AV2_BOP_BIT_AND;
	else if (op == "bor")	bop.op = Operator::AV2_BOP_BIT_OR;
	else if (op == "bxor")	bop.op = Operator::AV2_BOP_BIT_XOR;
	else if (op == "pow")	bop.op = Operator::AV2_BOP_POW;
	else if (op == "atan2")	bop.op = Operator::AV2_BOP_ATAN2;
	else if (op == "apush")	bop.op = Operator::AV2_BOP_PUSH;
	else if (op == "neg")	bop.op = Operator::AV2_UOP_NEGATE;
	else if (op == "inc")	bop.op = Operator::AV2_UOP_INCREMENT;
	else if (op == "dec")	bop.op = Operator::AV2_UOP_DECREMENT;
	else if (op == "inv")	bop.op = Operator::AV2_UOP_INVERSE;
	else if (op == "sin")	bop.op = Operator::AV2_UOP_SIN;
	else if (op == "cos")	bop.op = Operator::AV2_UOP_COS;
	else if (op == "tan")	bop.op = Operator::AV2_UOP_TAN;
	else if (op == "asin")	bop.op = Operator::AV2_UOP_ASIN;
	else if (op == "acos")	bop.op = Operator::AV2_UOP_ACOS;
	else if (op == "atan")	bop.op = Operator::AV2_UOP_ATAN;
	else if (op == "sinh")	bop.op = Operator::AV2_UOP_SINH;
	else if (op == "cosh")	bop.op = Operator::AV2_UOP_COSH;
	else if (op == "tanh")	bop.op = Operator::AV2_UOP_TANH;
	else if (op == "log2")	bop.op = Operator::AV2_UOP_LOG2;
	else if (op == "log10")	bop.op = Operator::AV2_UOP_LOG10;
	else if (op == "ln")	bop.op = Operator::AV2_UOP_LN;
	else if (op == "sqrt")	bop.op = Operator::AV2_UOP_SQRT;
	else if (op == "lnot")	bop.op = Operator::AV2_UOP_LOGIC_NOT;
	else if (op == "bnot")	bop.op = Operator::AV2_UOP_BIT_NOT;
	else if (op == "apop")	bop.op = Operator::AV2_UOP_POP;
	else if (op == "strfy")	bop.op = Operator::AV2_UOP_TOSTRING;
	else context.error("Invalid/Unsupported operation!");
	if (context.peek().type == LTS_TT_OPEN_BRACKET) {
		bop.count = context.expectNext(LTS_TT_OPEN_BRACKET).getNext(LTS_TT_INTEGER, "repetition count").getUnsigned();
		context.expectNext(LTS_TT_CLOSE_BRACKET);
	}
	if (context.peek().type == LTS_TT_LESS_THAN) {
		bop.sameType = true;
		auto const type = context.expectNext(LTS_TT_LESS_THAN).getNext(LTS_TT_IDENTIFIER, "basic type").getString();
		if (context.peek().type == LTS_TT_COLON) {
			bop.immediate = true;
			context.expectNext(LTS_TT_COLON).next();
			value = processConstant(context);
		}
		context.expectNext(LTS_TT_GREATER_THAN);
		switch (Makai::hash(type)) {
			case Makai::hash("bool"):	bop.assume = BasicType::AV2_BT_BOOL;	break;
			case Makai::hash("i8"):		bop.assume = BasicType::AV2_BT_INT8;	break;
			case Makai::hash("u8"):		bop.assume = BasicType::AV2_BT_UINT8;	break;
			case Makai::hash("i16"):	bop.assume = BasicType::AV2_BT_INT16;	break;
			case Makai::hash("u16"):	bop.assume = BasicType::AV2_BT_UINT16;	break;
			case Makai::hash("i32"):	bop.assume = BasicType::AV2_BT_INT32;	break;
			case Makai::hash("u32"):	bop.assume = BasicType::AV2_BT_UINT32;	break;
			case Makai::hash("i64"):	bop.assume = BasicType::AV2_BT_INT64;	break;
			case Makai::hash("u64"):	bop.assume = BasicType::AV2_BT_UINT64;	break;
			case Makai::hash("f32"):	bop.assume = BasicType::AV2_BT_REAL32;	break;
			case Makai::hash("f64"):	bop.assume = BasicType::AV2_BT_REAL64;	break;
			case Makai::hash("f128"):	bop.assume = BasicType::AV2_BT_REAL128;	break;
			case Makai::hash("char"):	bop.assume = BasicType::AV2_BT_CHAR;	break;
			case Makai::hash("vec"):	bop.assume = BasicType::AV2_BT_VECTOR;	break;
			case Makai::hash("mat"):	bop.assume = BasicType::AV2_BT_MATRIX;	break;
			case Makai::hash("str"):	bop.assume = BasicType::AV2_BT_STRING;	break;
			case Makai::hash("void"):
			case Makai::hash("nil"): return;
			case Makai::hash("bin"):
			case Makai::hash("type"):
			case Makai::hash("any"): bop.sameType = false; break;
			default: context.error("Invalid basic type!");
		}
		if (!value.isUndefined()) {
			if (!value.isBoolean() && (bop.assume == BasicType::AV2_BT_BOOL))
				context.error("Type mismatch");
			if (!value.isNumber() && (
				bop.assume == BasicType::AV2_BT_INT8
			or	bop.assume == BasicType::AV2_BT_UINT8
			or	bop.assume == BasicType::AV2_BT_INT16
			or	bop.assume == BasicType::AV2_BT_UINT16
			or	bop.assume == BasicType::AV2_BT_INT32
			or	bop.assume == BasicType::AV2_BT_UINT32
			or	bop.assume == BasicType::AV2_BT_INT64
			or	bop.assume == BasicType::AV2_BT_UINT64
			or	bop.assume == BasicType::AV2_BT_REAL32
			or	bop.assume == BasicType::AV2_BT_REAL64
			or	bop.assume == BasicType::AV2_BT_REAL128
			)) context.error("Type mismatch");
			if (!value.isString() && (bop.assume == BasicType::AV2_BT_STRING))
				context.error("Type mismatch");
		}
	}
	context.add(Instruction::Name::AV2_IN_OP, bop);
	if (!value.isUndefined()) {
		MAKAILIB_DEBUGLN_FULL("Immediate: ", uint64(bop.assume));
		switch (bop.assume) {
			case BasicType::AV2_BT_BOOL:
			case BasicType::AV2_BT_UINT8:
			case BasicType::AV2_BT_UINT16:
			case BasicType::AV2_BT_UINT32:
			case BasicType::AV2_BT_UINT64: context.add(value.getUnsigned()); break;
			case BasicType::AV2_BT_INT8:
			case BasicType::AV2_BT_INT16:
			case BasicType::AV2_BT_INT32:
			case BasicType::AV2_BT_INT64: context.add(value.getSigned()); break;
			case BasicType::AV2_BT_REAL32:
			case BasicType::AV2_BT_REAL64:
			case BasicType::AV2_BT_REAL128: context.add(value.getReal()); break;
			case BasicType::AV2_BT_STRING: context.addStringLiteral(value.getString()); break;
			default: context.error("Invalid immediate operation!");
		}
	}
}

static void doCompare(Context& context) {
	auto const id = context.getNext(LTS_TT_IDENTIFIER, "comparison").getString();
	Instruction::Comparison cmp;
	Makai::Data::Value value;
	if (id == "less" || id == "l")					cmp.comp = Comparator::AV2_OP_LESS_THAN;
	else if (id == "greater" || id == "g")			cmp.comp = Comparator::AV2_OP_GREATER_THAN;
	else if (id == "equals" || id == "e")			cmp.comp = Comparator::AV2_OP_EQUALS;
	else if (id == "notequals" || id == "ne")		cmp.comp = Comparator::AV2_OP_NOT_EQUALS;
	else if (id == "greaterequals" || id == "ge")	cmp.comp = Comparator::AV2_OP_GREATER_EQUALS;
	else if (id == "lessequals" || id == "le")		cmp.comp = Comparator::AV2_OP_LESS_EQUALS;
	else if (id == "order" || id == "o")			cmp.comp = Comparator::AV2_OP_THREEWAY;
	else context.error("Invalid comparison!");
	if (context.peek().type == LTS_TT_LESS_THAN) {
		cmp.sameType = true;
		auto const type = context.expectNext(LTS_TT_LESS_THAN).getNext(LTS_TT_IDENTIFIER, "basic type").getString();
		if (context.peek().type == LTS_TT_COLON) {
			cmp.immediate = true;
			context.expectNext(LTS_TT_COLON).next();
			value = processConstant(context);
		}
		context.expectNext(LTS_TT_GREATER_THAN);
		switch (Makai::hash(type)) {
			case Makai::hash("bool"):	cmp.assume = BasicType::AV2_BT_BOOL;	break;
			case Makai::hash("i8"):		cmp.assume = BasicType::AV2_BT_INT8;	break;
			case Makai::hash("u8"):		cmp.assume = BasicType::AV2_BT_UINT8;	break;
			case Makai::hash("i16"):	cmp.assume = BasicType::AV2_BT_INT16;	break;
			case Makai::hash("u16"):	cmp.assume = BasicType::AV2_BT_UINT16;	break;
			case Makai::hash("i32"):	cmp.assume = BasicType::AV2_BT_INT32;	break;
			case Makai::hash("u32"):	cmp.assume = BasicType::AV2_BT_UINT32;	break;
			case Makai::hash("i64"):	cmp.assume = BasicType::AV2_BT_INT64;	break;
			case Makai::hash("u64"):	cmp.assume = BasicType::AV2_BT_UINT64;	break;
			case Makai::hash("f32"):	cmp.assume = BasicType::AV2_BT_REAL32;	break;
			case Makai::hash("f64"):	cmp.assume = BasicType::AV2_BT_REAL64;	break;
			case Makai::hash("f128"):	cmp.assume = BasicType::AV2_BT_REAL128;	break;
			case Makai::hash("char"):	cmp.assume = BasicType::AV2_BT_CHAR;	break;
			case Makai::hash("vec"):	cmp.assume = BasicType::AV2_BT_VECTOR;	break;
			case Makai::hash("mat"):	cmp.assume = BasicType::AV2_BT_MATRIX;	break;
			case Makai::hash("str"):	cmp.assume = BasicType::AV2_BT_STRING;	break;
			case Makai::hash("void"):
			case Makai::hash("nil"): return;
			case Makai::hash("bin"):
			case Makai::hash("type"):
			case Makai::hash("any"): cmp.sameType = false; break;
			default: context.error("Invalid basic type!");
		}
		if (!value.isUndefined()) {
			if (!value.isBoolean() && (cmp.assume == BasicType::AV2_BT_BOOL))
				context.error("Type mismatch");
			if (!value.isNumber() && (
				cmp.assume == BasicType::AV2_BT_INT8
			or	cmp.assume == BasicType::AV2_BT_UINT8
			or	cmp.assume == BasicType::AV2_BT_INT16
			or	cmp.assume == BasicType::AV2_BT_UINT16
			or	cmp.assume == BasicType::AV2_BT_INT32
			or	cmp.assume == BasicType::AV2_BT_UINT32
			or	cmp.assume == BasicType::AV2_BT_INT64
			or	cmp.assume == BasicType::AV2_BT_UINT64
			or	cmp.assume == BasicType::AV2_BT_REAL32
			or	cmp.assume == BasicType::AV2_BT_REAL64
			or	cmp.assume == BasicType::AV2_BT_REAL128
			)) context.error("Type mismatch");
			if (!value.isString() && (cmp.assume == BasicType::AV2_BT_STRING))
				context.error("Type mismatch");
		}
	}
	context.add(Instruction::Name::AV2_IN_COMPARE, cmp);
	if (!value.isUndefined()) {
		MAKAILIB_DEBUGLN_FULL("Immediate: ", uint64(cmp.assume));
		switch (cmp.assume) {
			case BasicType::AV2_BT_BOOL:
			case BasicType::AV2_BT_UINT8:
			case BasicType::AV2_BT_UINT16:
			case BasicType::AV2_BT_UINT32:
			case BasicType::AV2_BT_UINT64: context.add(value.getUnsigned()); break;
			case BasicType::AV2_BT_INT8:
			case BasicType::AV2_BT_INT16:
			case BasicType::AV2_BT_INT32:
			case BasicType::AV2_BT_INT64: context.add(value.getSigned()); break;
			case BasicType::AV2_BT_REAL32:
			case BasicType::AV2_BT_REAL64:
			case BasicType::AV2_BT_REAL128: context.add(value.getReal()); break;
			case BasicType::AV2_BT_STRING: context.addStringLiteral(value.getString()); break;
			default: context.error("Invalid immediate operation!");
		}
	}
}

static void doYield(Context& context) {
	context.add(Instruction::Name::AV2_IN_YIELD, Instruction::Waiting{.dynamic = false, .once = true});
}

static void doAwait(Context& context, bool const dyn = false) {
	Instruction::Waiting wait{.dynamic = dyn};
	if (dyn) {
		context.add(
			Instruction::Name::AV2_IN_YIELD,
			wait
		);
	} else {
		auto const amount = context.getNext(LTS_TT_INTEGER).getUnsigned();
		if (!amount) return;
		if (amount == 1) wait.once = true;
		context.add(
			Instruction::Name::AV2_IN_YIELD,
			wait
		);
		if (!wait.once)
			context.add(amount);
	}
}

static void doCast(Context& context, bool const dyn = false) {
	Instruction::Casting cast{.dynamic = dyn};
	if (context.peek().text == "ref") {
		context.next();
		cast.noCopy = true;
	}
	if (!dyn) {
		context.next();
		auto const type = resolvePath(context);
		if (context.types.contains(type)) {
			context.add(Instruction::Name::AV2_IN_CAST, cast);
			context.add(context.getType(type)->id);
		} else context.error("Type with name [" + type + "] does not exist!");
	} else {
		context.add(
			Instruction::Name::AV2_IN_CAST,
			cast
		);
	}
}

static void doUnsafeCast(Context& context, bool const dyn = false) {
	if (!dyn) {
		context.next();
		auto const type = resolvePath(context);
		if (context.types.contains(type)) {
			context.add(
				Instruction::Name::AV2_IN_CAST,
				Instruction::Casting{.unsafe = true}
			);
			context.add(context.getType(type)->id);
		} else context.error("Type with name [" + type + "] does not exist!");
	} else {
		context.add(
			Instruction::Name::AV2_IN_CAST,
			Instruction::Casting{.dynamic = true, .unsafe = true}
		);
	}
}

static void doRandomNumber(Context& context) {
	Instruction::Randomness rng;
	auto id = context.getNext(LTS_TT_IDENTIFIER, "RNG operation").getString();
	if (id == "setseed")		rng.setSeed					= true;
	else if (id == "getseed")	rng.getSeed					= true;
	else if (id == "reseed")	rng.setSeed = rng.getSeed	= true;
	else if (id == "safe" || id == "fast") {
		rng.secure = id == "safe";
		if (context.getNext(LTS_TT_IDENTIFIER) && context.value().getString() == "bounded")
			rng.bounded = true;
		else context.pad(1);
	} else context.error("Invalid RNG operation!");
}

static Makai::String declareJumpTarget(Context& context) {
	auto const name = resolvePath(context);
	context.registerLandingPoint(name);
	context.expectNext(LTS_TT_COLON);
	return name;
}

static void doDynamic(Context& context) {
	auto const id = context.getNext(LTS_TT_IDENTIFIER, "dynamic operation").getString();
	if (id == "jump" || id == "go")
		doJump(context, true);
	else if (id == "call" || id == "do")
		doCall(context, true);
	else if (id == "cast" || id == "as")
		doCast(context, true);
	else if (id == "field" || id == "at")
		doField(context, false, true);
	else if (id == "set")
		doField(context, true, true);
	else if (id == "rewrite")
		doUnsafeCast(context, true);
	else if (id == "is")
		doTypeCheck(context, true);
	else if (id == "await")
		doAwait(context, true);
	else context.error("Invalid dynamic operation!");
}

static void doSelect(Context& context) {
	Instruction::Selection select = {.mode = context.globalJumpMode};
	auto const inst = context.add(Instruction::Name::AV2_IN_SELECT);
	context.expectNext(LTS_TT_OPEN_BRACKET);
	while (true) {
		if (context.next().has(LTS_TT_CLOSE_BRACKET)) break;
		context.addJumpTarget(resolvePath(context), select.mode);
		++select.count;
	}
	if (select.count < 2)
		context.error("Select must have at least two targets!");
	context.update(inst, Makai::Cast::bit<uint32>(select));
}

static void doUnbind(Context& context, bool const dynamic = false) {
	Instruction::Clear clear{.dyn = dynamic};
	auto const loc = getDataLocation(context);
}

static void doCreate(Context& context, bool const dynamic = false) {
	Instruction::Create create{
		.dyn = dynamic,
		.forArray = false,
		.dynSize = false,
		.andInit = context.token().text == "create"
	};
	if (context.peek().type == LTS_TT_OPEN_BRACKET) {
		create.forArray = true;
		context.next();
	} else if (context.peek().type == LTS_TT_STAR) {
		create.forArray	= true;
		create.dynSize	= true;
		context.next();
	}
	context.add(Instruction::Name::AV2_IN_CREATE, create);
	if (!create.dyn) {
		context.next();
		auto const name = resolvePath(context);
		if (!context.types.contains(name))
			context.error("This type does not exist!");
		auto const t = context.getType(name);
		if (create.forArray && !t->flags.isArray)
			context.error("Type is not an array type!");
		context.add(t->id);
	}
	if (create.forArray && !create.dynSize) {
		context.add(
			context
				.expectNext(LTS_TT_COLON)
				.getNext(LTS_TT_INTEGER)
				.getUnsigned()
		);
		context.expectNext(LTS_TT_CLOSE_BRACKET);
	}
}

static void doInitialize(Context& context) {
	context.add(Instruction::Name::AV2_IN_INITIALIZE);
}

static void doBreakpoint(Context& context) {
	context.add(Instruction::Name::AV2_IN_BREAKPOINT);
}

static void doSpread(Context& context) {
	Instruction::Spreading spread {};
	auto const offset = context.peek().type != LTS_TT_OPEN_BRACKET ? context.getNext(LTS_TT_INTEGER).getUnsigned() : 0;
	auto const count = context.expectNext(LTS_TT_OPEN_BRACKET).getNext(LTS_TT_INTEGER).getUnsigned();
	context.expectNext(LTS_TT_CLOSE_BRACKET);
	context.add(Instruction::Name::AV2_IN_SPREAD, spread);
	context.add(offset);
	context.add(count);
}

static void declareTypeFields(Context& context, Context::Declaration& type) {
	if (type.fields.size())
		context.error("Redeclaration of type fields are not allowed!");
	else if (
		type.flags.isDynamic
	or	type.flags.isArray
	or	type.flags.isEnum
	or	type.flags.isBasic
	) context.error("Cannot declare fields on basic, array, enum, and dynamic types!");
	type.flags.isStructure = true;
	context.expectNext(Type{'['});
	while (true) {
		if (context.next().has(Type{']'})) break;
		auto const field = resolvePath(context);
		if (!context.types.contains(field))
			context.error("Field type does not exist!");
		type.fields.pushBack(context.getType(field)->id);
	}
}

static void validateType(Context& context, Context::Declaration& type) {
		MAKAILIB_DEBUGLN_FULL("Name: ", type.name);
		MAKAILIB_DEBUGLN_FULL("Flags: ", Makai::bitcast<uint64>(type.flags));
	if (type.base && !(type.flags.isArray || type.flags.isEnum || type.flags.isNullable || type.flags.isFunction)) {
		auto& base = *context.getTypeByID(type.base);
		Makai::violate<uint64>(type.flags) |= Makai::bitcast<uint64>(base.flags);
		if (type.fields.size())
			type.fields.insert(base.fields, 0);
		else type.fields.appendBack(base.fields);
	}
	if (
		!(type.flags.isArray || type.flags.isEnum || type.flags.isNullable || type.flags.isFunction)
		&& type.base && context.getTypeByID(*type.base)->flags.isFinal
	)
		context.error("Final types cannot be inherited from!");
	if (!type.basic) {
		if (type.alignment && !(type.flags.isValueType))
			context.error("Only value types can have alignment size!");
		if (!type.alignment && type.flags.isValueType)
			context.error("Value types must have an alignment!");
	}
	if (type.flags.isValueType) {
		for (auto& field : type.fields) {
			if (!(context.getTypeByID(field)->flags.isValueType))
				context.error("Value types can only contain other value types!");
			if (context.getTypeByID(field)->flags.isArray)
				context.error("Value types cannot contain arrays!");
		}
		if (type.flags.isArray) {
			if (!(context.getTypeByID(*type.base)->flags.isArray))
				context.error("Value arrays of other arrays are forbidden!");
			if (!(context.getTypeByID(*type.base)->flags.isValueType))
				context.error("Value arrays can only contain value types!");
		}
	}
	if (type.flags.isArray && type.fields.size())
		context.error("Arrays cannot contain fields!");
	if (
		type.flags.isArray
	&&	type.flags.isStructure
	) context.error("Cannot have a type be both an array and a structure!");
	if (
		type.flags.isDynamic
	&&	type.flags.isValueType
	) context.error("Cannot have a dynamic value type!");
	if (
		type.flags.isBasic
	&&	(
			type.flags.isStructure
		or	type.flags.isArray
		or	type.flags.isProxy
		or	type.flags.isDynamic
		or	type.flags.isFunction
		)
	) context.error("Basic types cannot be structures, arrays, proxies, functions, or dynamic types!");
	if (
		type.flags.isStructure
	&&	(
			type.flags.isArray
		or	type.flags.isBasic
		)
	) context.error("Structure types cannot be basic or array types!");
	if (type.flags.isEmpty) {
		if (type.alignment) context.error("Empty types cannot have size nor alignment!");
		if (
			type.flags.isArray
		or	type.flags.isValueType
		or	type.flags.isStructure
		or	type.flags.isDynamic
		or	type.flags.isPointer
		or	type.flags.isEnum
		or	type.flags.isFunction
		) context.error("Malformed empty type!");
		type.byteSize	= 0;
		type.alignment	= 0;
	}
	if (type.flags.isCopyable) {
		if (type.flags.isArray) {
			if (!(context.getTypeByID(*type.base)->flags.isCopyable))
				context.error("Clonable arrays must contain clonable elements!");
		} else for (auto const f: type.fields) {
			auto& field = *context.getTypeByID(f);
			if (!(field.flags.isCopyable))
				context.error("Clonable structures must contain clonable fields!");
		}
	}
	if (type.fields.size() && !(type.flags.isStructure))
		context.error("Fields can only be declared on structures!");
	if (!type.basic) {
		if (type.flags.isStructure) {
			for (auto& field: type.fields)
				type.byteSize += context.getTypeByID(field)->byteSize;
			type.byteSize = (type.byteSize / type.alignment + 1) * type.alignment;
		} else if (type.flags.isArray) {
			auto const base = context.getTypeByID(type.base);
			type.byteSize	= base->byteSize;
			type.alignment	= base->alignment;
		}
	} else if (type.basic != BasicType::AV2_BT_ANY && type.basic != BasicType::AV2_BT_VOID) {
		type.flags.isValueType = true;
		type.flags.isCopyable = true;
		type.flags.isFinal = true;
		if (type.basic == BasicType::AV2_BT_STRING or type.basic == BasicType::AV2_BT_BYTES)
			type.flags.isValueType = false;
	}
	if (type.flags.isValueType && type.flags.isProxy)
		context.error("Proxy types cannot be value types!");
}

static void declareTypeOperators(Context& context, Context::Declaration& type) {}

static void declareTypeCasts(Context& context, Context::Declaration& type) {}

static void declareTypeMeta(Context& context, Context::Declaration& type) {
	context.expectNext(Type{'['});
	while (true) {
		if (context.next().has(Type{']'})) break;
		auto const key = resolvePath(context);
		if (type.meta.contains(key))
			context.error("Meta attribute has already been declared!");
		context.next();
		if (context.has(LTS_TT_BACKTICK_STRING))
			type.meta[key] = Makai::FLOW::parse(context.get(LTS_TT_BACKTICK_STRING).getString());
		else if (context.has(LTS_TT_BANG))
			type.meta[key] = Makai::FLOW::Value::object();
		else context.error("Expected attribute value or '.' here!");
	}
}

static void declareType(Context& context) {
	context.next();
	auto const name = resolvePath(context);
	auto const type = new Context::Declaration();
	type->name = name;
	type->hash = Makai::hash(name);
	context.expectNext(Type{'['});
	while (true) {
		if (context.next().has(Type{']'})) break;
		auto const flag = context.get(LTS_TT_IDENTIFIER, "type flag").getString();
		if (flag == "basic") {
			type->flags.isBasic = true;
			auto const basic =
				context
					.expectNext(Type{'<'})
					.getNext(LTS_TT_IDENTIFIER, "basic type")
					.getString()
			;
			type->byteSize = 0;
			type->alignment = 1;
			type->hash = hash(basic.toString());
			switch (type->hash) {
				case Makai::hash("bool"):	type->basic = BasicType::AV2_BT_BOOL;		type->byteSize = sizeof(bool);				break;
				case Makai::hash("i8"):		type->basic = BasicType::AV2_BT_INT8;		type->byteSize = sizeof(int8);				break;
				case Makai::hash("u8"):		type->basic = BasicType::AV2_BT_UINT8;		type->byteSize = sizeof(uint8);				break;
				case Makai::hash("i16"):	type->basic = BasicType::AV2_BT_INT16;		type->byteSize = sizeof(int16);				break;
				case Makai::hash("u16"):	type->basic = BasicType::AV2_BT_UINT16;		type->byteSize = sizeof(uint16);			break;
				case Makai::hash("i32"):	type->basic = BasicType::AV2_BT_INT32;		type->byteSize = sizeof(int32);				break;
				case Makai::hash("u32"):	type->basic = BasicType::AV2_BT_UINT32;		type->byteSize = sizeof(uint32);			break;
				case Makai::hash("i64"):	type->basic = BasicType::AV2_BT_INT64;		type->byteSize = sizeof(int64);				break;
				case Makai::hash("u64"):	type->basic = BasicType::AV2_BT_UINT64;		type->byteSize = sizeof(uint64);			break;
				case Makai::hash("f32"):	type->basic = BasicType::AV2_BT_REAL32;		type->byteSize = sizeof(float32);			break;
				case Makai::hash("f64"):	type->basic = BasicType::AV2_BT_REAL64;		type->byteSize = sizeof(float64);			break;
				case Makai::hash("f128"):	type->basic = BasicType::AV2_BT_REAL128;	type->byteSize = sizeof(float128);			break;
				case Makai::hash("char"):	type->basic = BasicType::AV2_BT_CHAR;		type->byteSize = sizeof(Makai::UTF8Char);	break;
				case Makai::hash("str"):	type->basic = BasicType::AV2_BT_STRING;		type->byteSize = sizeof(Makai::UTF8String);	break;
				case Makai::hash("vec"):	type->basic = BasicType::AV2_BT_VECTOR;		type->byteSize = sizeof(Makai::Vector4);	break;
				case Makai::hash("mat"):	type->basic = BasicType::AV2_BT_MATRIX;		type->byteSize = sizeof(Makai::Matrix4x4);	break;
				case Makai::hash("bin"):	type->basic = BasicType::AV2_BT_BYTES;		type->byteSize = sizeof(Makai::Bytes<>);	break;
				case Makai::hash("type"):	type->basic = BasicType::AV2_BT_TYPEID;		type->byteSize = sizeof(u64);				break;
				case Makai::hash("jump"):	type->basic = BasicType::AV2_BT_JUMPID;		type->byteSize = sizeof(u64);				break;
				case Makai::hash("call"):	type->basic = BasicType::AV2_BT_CALLID;		type->byteSize = sizeof(u64);				break;
				case Makai::hash("void"):	type->basic = BasicType::AV2_BT_VOID;		type->alignment = 0;						break;
				case Makai::hash("any"):	type->basic = BasicType::AV2_BT_ANY;		type->alignment = 0;						break;
				case Makai::hash("nil"):	type->basic = BasicType::AV2_BT_NULL;		type->alignment = 0;						break;
				default: context.error("Invalid basic type!");
			}
			context.expectNext(Type{'>'});
		}
		else if (flag == "nil") {
			if (type->base)
				context.error("Redeclaration of nullable base type!");
			type->flags.isNullable = true;
			context.expectNext(Type{'<'}).next();
			auto const base = resolvePath(context);
			if (context.types.contains(base))
				type->base = context.getType(base)->id;
			else context.error("Base type does not exist!");
			context.expectNext(Type{'>'});
		}
		else if (flag == "derived") {
			if (type->base)
				context.error("Redeclaration of base type!");
			context.expectNext(Type{'<'}).next();
			auto const base = resolvePath(context);
			if (context.types.contains(base))
				type->base = context.getType(base)->id;
			else context.error("Base type does not exist!");
			context.expectNext(Type{'>'});
		} else if (flag == "array") {
			if (type->base)
				context.error("Redeclaration of element type!");
			type->flags.isArray = true;
			context.expectNext(Type{'<'}).next();
			auto const base = resolvePath(context);
			if (context.types.contains(base))
				type->base = context.getType(base)->id;
			else context.error("Element type does not exist!");
			context.expectNext(Type{'>'});
		} else if (flag == "enum") {
			if (type->base)
				context.error("Redeclaration of enumeration base type!");
			type->flags.isEnum = true;
			context.expectNext(Type{'<'}).next();
			auto const base = resolvePath(context);
			if (context.types.contains(base))
				type->base = context.getType(base)->id;
			else context.error("Base type does not exist!");
			context.expectNext(Type{'>'});
		} else if (flag == "fn") {
			if (type->base)
				context.error("Redeclaration of function type!");
			type->flags.isFunction = true;
			type->basic = BasicType::AV2_BT_CALLID;
			context.expectNext(Type{'<'}).next();
			auto const ret = resolvePath(context);
			if (context.types.contains(ret))
				type->base = context.getType(ret)->id;
			else context.error("Return type does not exist!");
			context.expectNext(Type{'('}).next();
			while (context.peek().type != Type{')'}) {
				auto const arg = resolvePath(context);
				if (context.types.contains(arg))
					type->fields.pushBack(context.getType(arg)->id);
				else context.error("Argument type does not exist!");
			}
			context.expectNext(Type{')'});
			context.expectNext(Type{'>'});
		} else if (flag == "value")	type->flags.isValueType = true;
		else if (flag == "empty")	type->flags.isEmpty = true;
		else if (flag == "discard")	type->flags.hasNoResult = true;
		else if (flag == "dyn")		type->flags.isDynamic = true;
		else if (flag == "struct")	type->flags.isStructure = true;
		else if (flag == "pack") {
			if (type->alignment)
				context.error("Redefinition of alignment!");
			type->alignment = 1;
		} else if (flag == "align") {
			if (type->alignment)
				context.error("Redefinition of alignment!");
			type->alignment =
				context
					.expectNext(Type{'('})
					.getNext(LTS_TT_INTEGER, "byte alignment")
					.getUnsigned()
			;
			if (!type->alignment)
				context.error("Cannot have empty alignment!");
			context.expectNext(Type{')'});
		} else if (flag == "fields") {
			declareTypeFields(context, *type);
		} else if (flag == "operators") {
			declareTypeOperators(context, *type);
		} else if (flag == "casts") {
			declareTypeCasts(context, *type);
		} else if (flag == "copy")	type->flags.isCopyable = true;
		else if (flag == "proxy")	type->flags.isProxy = true;
		else if (flag == "final")	type->flags.isFinal = true;
		else if (flag == "meta")
			declareTypeMeta(context, *type);
		else context.error("Invalid flag!");
	}
	validateType(context, *type);
	if (!context.types.contains(name))
		context.addType(name, type);
	else context.error("Redeclaration of previously-declared type!");
}

static void declareSymbolAlias(Context& context, Makai::Dictionary<Makai::Instance<Context::Reference>>& syms) {
	if (context.has(LTS_TT_IDENTIFIER) && context.value().getString() == "shared") {
		Makai::Instance<Context::Reference> share = share.create();
		context.next();
		auto const name = resolvePath(context);
		if (syms.contains(name))
			context.error("Symbol name is already in use!");
		context.expectNext(Type{':'}).expectNext(Type{'['}).next();
		share->module = resolvePath(context, true);
		context.expectNext(Type{':'}).next();
		share->name = resolvePath(context, true);
		context.expectNext(Type{']'});
		syms[name]	= share;
	} else {
		auto const name = resolvePath(context);
		if (syms.contains(name))
			context.error("Symbol name is already in use!");
		context.expectNext(Type{':'}).next();
		auto const symName = resolvePath(context);
		if (!syms.contains(symName))
			context.error("Symbol to be aliased does not exist!");
		syms[name]	= syms[symName];
	}
}

static void declareAlias(Context& context) {
	auto const what = context.getNext(LTS_TT_IDENTIFIER, "alias type").getString();
	if (what == "type")		declareSymbolAlias(context, context.types);
	else if (what == "fn")	declareSymbolAlias(context, context.methods);
	else context.error("Invalid aliasing!");
}

static void getMethodAttriutes(Context& context, Context::Method& method) {
	while (context.next().has(LTS_TT_IDENTIFIER)) {
		auto const attr = context.get(LTS_TT_IDENTIFIER, "visibility").getString();
		if (attr == "local")
			method.local = true;
		else if (attr == "global")
			method.local = false;
		else if (attr == "required")
			method.flags.isOptional = false;
		else if (attr == "optional")
			method.flags.isOptional = true;
		else break;
	}
}

static void declareMethodPrototype(Context& context) {
	auto const method = new Context::Method();
	getMethodAttriutes(context, *method);
	auto id = resolvePath(context);
	if (context.types.contains(id))
		method->retType = context.getType(id)->id;
	else context.error("Return type does not exist!");
	context.expectNext(Type{'('});
	while (true) {
		if (context.next().has(Type{')'})) break;
		id = resolvePath(context);
		if (context.types.contains(id))
			method->argTypes.pushBack(context.getType(id)->id);
		else context.error("Argument type does not exist!");
	}
	context.next();
	auto const name = resolvePath(context);
	if (context.methods.contains(name))
		context.error("Redeclaration of previously-declared method!");
	context.addMethod(name, method);
}

static void declareOutboundMethod(Context& context) {
	auto const method = new Context::Method();
	context.expectNext(Type{'['});
	auto const outID = Makai::hash(context.getNext(LTS_TT_DOUBLE_QUOTE_STRING).getString());
	context.expectNext(Type{']'});
	method->hash = outID;
	getMethodAttriutes(context, *method);
	auto id = resolvePath(context);
	method->flags.isExternal = true;
	if (context.types.contains(id))
		method->retType = context.getType(id)->id;
	else context.error("Return type does not exist!");
	context.expectNext(Type{'('});
	while (true) {
		if (context.next().has(Type{')'})) break;
		id = resolvePath(context);
		if (context.types.contains(id))
			method->argTypes.pushBack(context.getType(id)->id);
		else context.error("Argument type does not exist!");
	}
	context.next();
	auto const name = resolvePath(context);
	if (context.methods.contains(name))
		context.error("Redeclaration of previously-declared method!");
	context.addMethod(name, method);
}

static void declareSharedMethod(Context& context) {
	auto const isFFI = context.token().text == "ffi";
	auto const method = new Context::Method();
	context.expectNext(Type{'['});
	auto const dynlibName = context.getNext(LTS_TT_DOUBLE_QUOTE_STRING).getString();
	context.expectNext(Type{':'});
	auto const outName = context.getNext(LTS_TT_DOUBLE_QUOTE_STRING).getString();
	auto const outID = Makai::hash(outName);
	context.expectNext(Type{']'});
	method->hash = outID;
	getMethodAttriutes(context, *method);
	auto id = resolvePath(context);
	method->flags.isExternal = method->flags.isShared = true;
	method->flags.isFFI = isFFI;
	method->outName = outName;
	if (isFFI) {
		if (context.program.ani->shared.libraries.find(dynlibName) == -1)
			context.program.ani->shared.libraries.pushBack(dynlibName);
		method->ffiLibName = dynlibName;
	} else {
		if (context.program.ani->shared.ffi.find(dynlibName) == -1)
		context.program.ani->shared.ffi.pushBack(dynlibName);
	}
	if (context.types.contains(id))
		method->retType = context.getType(id)->id;
	else context.error("Return type does not exist!");
	context.expectNext(Type{'('});
	while (true) {
		if (context.next().has(Type{')'})) break;
		id = resolvePath(context);
		if (context.types.contains(id))
			method->argTypes.pushBack(context.getType(id)->id);
		else context.error("Argument type does not exist!");
	}
	context.next();
	auto const name = resolvePath(context);
	if (context.methods.contains(name))
		context.error("Redeclaration of previously-declared method!");
	context.addMethod(name, method);
}

static void declareMethodBody(Context& context) {
	context.next();
	MAKAILIB_DEBUGLN_FULL("Body type: ", Context::Tokenizer::Token::asName(context.token().type));
	MAKAILIB_DEBUGLN_FULL("Body text: ", context.token().text);
	if (context.has(Type{'.'})) {
		if (context.methodStack.empty())
			context.error("Missing method body!");
		auto const method = context.methodStack.popBack();
		method->size = context.program.code.size() - method->size;
	} else {
		auto const name = resolvePath(context);
		if (!context.methods.contains(name))
			context.error("Method prototype does not exist!");
		auto const method = context.getMethod(name);
		if (
			method->flags.isExternal
		or	method->flags.isShared
		) context.error("Cannot declare a body for a shared/external method!");
		context.methodStack.pushBack(method);
		context.registerLandingPoint(method->jump);
		method->entrypoint = context.jumps[method->jump];
		method->size = context.program.code.size();
		context.expectNext(LTS_TT_COLON);
	}
}

static void declareFullMethod(Context& context) {
	context.error("[defn] declarations arew currently unimplemented!");
}

static void declareNamespaceStart(Context& context) {
	auto const name = resolvePath(context, true);
	context.moduleStack.pushBack(name);
}

static void declareNamespaceEnd(Context& context) {
	if (context.moduleStack.empty())
		context.error("Missing matching namespace opening statement!");
	context.moduleStack.popBack();
}

static void declareNamespace(Context& context) {
	if (context.next().has(Type{'.'}))
		declareNamespaceEnd(context);
	else declareNamespaceStart(context);
}

static void declareModule(Context& context) {
	context.expectNext(LTS_TT_OPEN_BRACKET);
	while (true) {
		if (context.next().has(LTS_TT_CLOSE_BRACKET)) break;
		auto const id = context.get(LTS_TT_IDENTIFIER, "module declaration").getString();
		if (id == "name") {
			if (context.program.name.size())
				context.error("Module name was already defined!");
			context.expectNext(Type{':'}).next();
			auto const name = resolvePath(context, true);
		};
	}
}

Makai::Instance<Module> resolveModule(Context& context, Makai::String const& name) {
	if (!context.linkedModules.contains(name))
		context.error("Required module [" + name + "] was not linked!");
	return context.linkedModules[name];
}

static void resolveImport(Context& context, Makai::String const& name) {
	auto const mod = resolveModule(context, name);
	for (auto& type: mod->sym.types)
		if (!type.source) context.addExternalType(
			mod->name,
			mod->name,
			new Context::Declaration(mod->detail.types[type.id])
		);
	for (auto& method: mod->sym.methods)
		if (!method.source) context.addExternalMethod(
			mod->name,
			mod->name,
			new Context::Method(mod->detail.methods[method.id])
		);
}

static void declareImport(Context& context) {
	context.next();
	auto const name = resolvePath(context, true);
	resolveImport(context, name);
}

static void declareEntry(Context& context) {
	if (context.entry.size())
		context.error("Redeclaration of previously-declared entry!");
	context.next();
	context.entry = resolvePath(context);
}

static void declareHook(Context& context) {
	context.expectNext(LTS_TT_OPEN_BRACKET);
	auto const signame = context.getNext(LTS_TT_DOUBLE_QUOTE_STRING);
	context.expectNext(LTS_TT_CLOSE_BRACKET);
	auto const hook = resolvePath(context);
	if (context.program.ani->in.contains(signame))
		context.error("Redeclaration of previously-declared hook!");
	if (!context.methods.contains(hook))
		context.error("Hook target has not been declared yet!");

	context.program.ani->in[signame] = context.getMethod(context.methods[hook]->name)->id;
}

static void declareBinaryType(Context& context) {
	auto const decl = context.getNext(LTS_TT_IDENTIFIER, "binary type").getString();
	if (decl == "program" or decl == "exe") 		context.program.type = Module::Type::AV2_CMT_EXE;
	else if (decl == "cli") 						context.program.type = Module::Type::AV2_CMT_CLI_EXE;
	else if (decl == "library" or decl == "lib")	context.program.type = Module::Type::AV2_CMT_LIBRARY;
	else context.error("Invalid binary type!");
}

static void declareBinaryVersion(Context& context) {
	context.next();
	auto const decl = context.getNext(LTS_TT_DOUBLE_QUOTE_STRING, "binary version").getString();
	context.program.version = context.program.version.deserialize(decl);
}

static void declareBinaryInfo(Context& context) {
	context.next();
	auto const decl = context.getNext(LTS_TT_IDENTIFIER, "binary declaration type").getString();
	if (decl == "ver")
		declareBinaryVersion(context);
	else if (decl == "type")
		declareBinaryType(context);
	else context.error("Invalid binary declaration!");
}

static void declareStringAlias(Context& context, Makai::String const& name) {
	if (context.hasStringAlias(name))
		context.error("Redeclaration of string alias!");
	context.next();
	switch (context.type()) {
		case LTS_TT_SINGLE_QUOTE_STRING:
		case LTS_TT_DOUBLE_QUOTE_STRING:
		case LTS_TT_BACKTICK_STRING:
		case LTS_TT_FR_SINGLE_QUOTE_STRING:
		case LTS_TT_FR_DOUBLE_QUOTE_STRING:
		case LTS_TT_JP_SINGLE_QUOTE_STRING:
		case LTS_TT_JP_DOUBLE_QUOTE_STRING:
			context.addStringAlias(name, context.addStringLiteral(context.value().getString()));
		break;
		case Type{'#'}:
			context.addStringAlias(name, getStringAliasLocation(context).id);
		default:
			context.error("Expected string here!");
		break;
	}
}

static void declareByteAlias(Context& context, Makai::String const& name) {
	if (context.hasByteAlias(name))
		context.error("Redeclaration of byte alias!");
	context.next();
	switch (context.type()) {
		case LTS_TT_SINGLE_QUOTE_STRING:
		case LTS_TT_DOUBLE_QUOTE_STRING:
		case LTS_TT_BACKTICK_STRING:
		case LTS_TT_FR_SINGLE_QUOTE_STRING:
		case LTS_TT_FR_DOUBLE_QUOTE_STRING:
		case LTS_TT_JP_SINGLE_QUOTE_STRING:
		case LTS_TT_JP_DOUBLE_QUOTE_STRING:
			context.addByteAlias(name, context.addByteLiteralFromBase64String(context.value().getString()));
		break;
		case Type{'#'}:
			context.addByteAlias(name, getByteAliasLocation(context).id);
		default:
			context.error("Expected string here!");
		break;
	}
}

static void declareConstant(Context& context) {
	context.next();
	auto const decl = resolvePath(context);
	context.expectNext(Type{'='});
	if (context.peek().type == LTS_TT_IDENTIFIER) {
		auto const tid = context.getNext(LTS_TT_IDENTIFIER, "value type").getString();
		if (tid == "str")		return declareStringAlias(context, decl);
		else if (tid == "bin")	return declareByteAlias(context, decl);
		else context.error("Invalid constant type!");
	}
	switch (context.peek().type) {
		case LTS_TT_SINGLE_QUOTE_STRING:
		case LTS_TT_DOUBLE_QUOTE_STRING:
		case LTS_TT_BACKTICK_STRING:
		case LTS_TT_FR_SINGLE_QUOTE_STRING:
		case LTS_TT_FR_DOUBLE_QUOTE_STRING:
		case LTS_TT_JP_SINGLE_QUOTE_STRING:
		case LTS_TT_JP_DOUBLE_QUOTE_STRING:
			return declareStringAlias(context, decl);
		break;
		default: context.error("Invalid constant type!");
	}
}

static void doDeclaration(Context& context) {
	auto const decl = context.getNext(LTS_TT_IDENTIFIER, "declaration type").getString();
	if (decl == "hook")
		declareHook(context);
	else if (decl == "def")
		declareMethodBody(context);
	else if (decl == "fn")
		declareMethodPrototype(context);
	else if (decl == "defn")
		declareFullMethod(context);
	else if (decl == "out")
		declareOutboundMethod(context);
	else if (decl == "shared" or decl == "ffi")
		declareSharedMethod(context);
	else if (decl == "type")
		declareType(context);
	else if (decl == "ns")
		declareNamespace(context);
	else if (decl == "alias")
		declareAlias(context);
	else if (decl == "module")
		declareModule(context);
	else if (decl == "import")
		declareImport(context);
	else if (decl == "entry")
		declareEntry(context);
	else if (decl == "bin")
		declareBinaryInfo(context);
	else if (decl == "const")
		declareConstant(context);
	else if (decl == "target") {
		context.next();
		declareJumpTarget(context);
	} else context.error("Invalid declaration!");
}

static void doExpression(Context& context) {
	if (context.has(Type{'@'}))
		return doDeclaration(context);
	auto const id = context.get(LTS_TT_IDENTIFIER, "instruction name").getString();
	if (id == "jump" || id == "go")				doJump(context);
	else if (id == "dynamic" || id == "dyn")	doDynamic(context);
	else if (id == "nop" || id == "next")		doNoOp(context);
	else if (id == "swap")						doStackSwap(context);
	else if (id == "flush")						doStackFlush(context);
	else if (id == "push")						doStackPush(context);
	else if (id == "pop")						doStackPop(context);
	else if (id == "clear")						doStackClear(context);
	else if (id == "blit")						doStackBlit(context);
	else if (id == "grow")						doStackGrow(context);
	else if (id == "return" || id == "ret")		doReturn(context);
	else if (id == "terminate" || id == "stop")	doHalt(context);
	else if (id == "error")						doHalt(context, true);
	else if (id == "call" || id == "do")		doCall(context);
	else if (id == "compare" || id == "cmp")	doCompare(context);
	else if (id == "enter" || id == "begin")	doScopeEnter(context);
	else if (id == "exit" || id == "end")		doScopeExit(context);
	else if (id == "bind")						doScopeBind(context);
	else if (id == "bring")						doScopeBring(context);
	else if (id == "keep")						doScopeKeep(context);
	else if (id == "decl")						doScopeDeclare(context);
	else if (id == "copy")						doCopy(context);
	else if (id == "context" || id == "mode")	{context.next(); doContext(context);}
	else if (id == "loose" || id == "strict")	doContext(context, true);
	else if (id == "operator" || id == "op")	doOperation(context);
	else if (id == "field" || id == "at")		doField(context, false);
	else if (id == "set")						doField(context, true);
	else if (id == "count")						doSizeOf(context);
	else if (id == "size")						doSizeOf(context, true);
	else if (id == "type")						doTypeGet(context);
	else if (id == "is")						doTypeCheck(context);
	else if (id == "yield")						doYield(context);
	else if (id == "await")						doAwait(context);
	else if (id == "cast" || id == "as")		doCast(context);
	else if (id == "rewrite")					doUnsafeCast(context);
	else if (id == "random" || id == "rng")		doRandomNumber(context);
	else if (id == "select" || id == "pick")	doSelect(context);
	else if (id == "unbind" || id == "drop")	doUnbind(context);
	else if (id == "create" || id == "new")		doCreate(context);
	else if (id == "init" || id == "make")		doInitialize(context);
	else if (id == "break")						doBreakpoint(context);
	else if (id == "spread" || id == "splat")	doSpread(context);
	else context.error("Invalid instruction!");
}

void Minima::invoke() {
	while (!context.empty()) {
		doExpression(context);
		context.next();
	}
	context.finalize();
	context.methods.filter(
		[] (auto const& lhs, auto const& rhs) {
			return lhs.value != rhs.value;
		}
	).filter(
		[this] (auto const& e) -> bool {
			MAKAILIB_DEBUGLN_FULL("Method: ", e.value->name);
			return e.value->module.empty() && !context.getMethod(e.key)->local;
		}
	);
	context.types.filter(
		[] (auto const& lhs, auto const& rhs) {
			return lhs.value != rhs.value;
		}
	).filter(
		[] (auto const& e) -> bool {
			return e.value->module.empty();
		}
	);
	context.program.detail.types.resize(context.types.size());
}

Makai::Anima::V2::Core::Module Minima::assemble(
	UTF8String const& fname,
	UTF8String const& file,
	bool const strip
) {
	Makai::Lexer::CStyle::TokenStream stream;
	stream.open(file);
	Makai::List<Assembler::BaseContext::Axiom> ax;
	Assembler::Minima::Context ctx;
	while (stream.next())
		ax.pushBack({stream.current(), true, fname});
	if (!stream.ok())
		throw Makai::Error::InvalidValue(
			"Parsing failure!",
			stream.error().value().what
		);
	ctx.put(ax);
	Assembler::Minima minAsm(ctx);
	minAsm.invoke();
	MAKAILIB_DEBUGLN_FULL("Total types: ", ctx.program.sym.types.size());
	MAKAILIB_DEBUGLN_FULL("Total methods: ", ctx.program.sym.methods.size());
	return ctx.program;
}
