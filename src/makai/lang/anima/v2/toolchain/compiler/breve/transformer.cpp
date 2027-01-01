#include "transformer.hpp"
#include "intermediate.hpp"
#include "resolver.hpp"

/*

[MikuTeto (+ Yi Xi)]
↑O↑   ▼O▼    Θ-▐▌
/|\   /|\   /|\!
/ \   / \   / \

 */

namespace Core = Makai::Anima::V2::Core;

using namespace Makai::Anima::V2::Toolchain::Compiler::Breve;
using namespace Transformer;

using Type = BaseContext::Tokenizer::Token::Type;

using enum BaseContext::Tokenizer::Token::Type;

using Token = BaseContext::Tokenizer::Token;

static ATransformer::Result expandVariable(
	ATransformer::Context& context,
	Node::Instance const& node,
	Makai::UTF8StringList path,
	Variable& var,
	bool const stack = false
);

static ATransformer::Result expandProperty(
	ATransformer::Context& context,
	Node::Instance const& node,
	Makai::UTF8StringList path,
	Property& prop,
	bool const stack = false
);

static ATransformer::Result expandVariable(
	ATransformer::Context& context,
	Node::Instance const& node,
	Makai::UTF8StringList path,
	Variable& var,
	bool const stack
) {
	if (var.fieldOf) {
		auto parent = context.resolve(path = path.sliced(0, -1));
		while (path.size()) {
			parent = context.resolve(path = path.sliced(0, -1));
			if (!parent) continue;
			if (parent->variable && parent->variable->type.asWeak() == var.fieldOf)
				break;
			if (parent->property && parent->property->type.asWeak() == var.fieldOf)
				break;
		}
		if (parent && parent->variable)
			expandVariable(context, node, path, *parent->variable, true);
		else if (parent && parent->property)
			expandProperty(context, node, path, *parent->property, true);
		else if (stack) context.top()->impl->writeMainLine("push", var.consume(node));
		ATransformer::Result out = {{"move top"}, var.scope.asStrong(), var.type.asStrong()};
		out.parent = var.fieldOf.asStrong();
		return out;
	} else
		return {var.consume(node), var.scope.asStrong(), var.type.asStrong()};
}

static ATransformer::Result expandProperty(
	ATransformer::Context& context,
	Node::Instance const& node,
	Makai::UTF8StringList path,
	Property& prop,
	bool const stack
) {
	auto const [get, isExact] = prop.getter->overloadFromTypes({});
	auto parent = context.resolve(path = path.sliced(0, -1));
	while (path.size()) {
		parent = context.resolve(path = path.sliced(0, -1));
		if (!parent) continue;
		if (parent->variable && parent->variable->type.asWeak() == prop.fieldOf)
			break;
		if (parent->property && parent->property->type.asWeak() == prop.fieldOf)
			break;
	}
	if (parent && parent->variable)
		expandVariable(context, node, path, *parent->variable, true);
	else if (parent && parent->property)
		expandProperty(context, node, path, *parent->property, true);
	context.top()->impl->writeMainLine("call", get->entry);
	return {{"move top"}, prop.scope.asStrong(), get->result};
}

static Makai::Nullable<Makai::UTF8String> addToStack(
	ATransformer::Context& context,
	Namespace::Instance const& ns,
	Node::Instance const& node
) {
	if (ns->variable) {
		if (ns->variable->context > ExecutionContext::AV2_TCB_EC_RUNTIME)
			return {{ns->variable->value.toString() + " " + ns->variable->type->basicNumberName()}};
		if (!ns->variable->exists())
			context.error(ns->variable->emptyVarError(), node);
		if (ns->variable->fieldOf && !ns->variable->staticEntity) {
			context.top()->impl->writeMainLine("at [", ns->variable->id, "]");
			return {"move top"};
		}
		return ns->variable->consume(node);
	} else if (ns->property) {
		auto const [ov, isExact] = ns->property->getter->overloadFromTypes(
			Makai::List<Namespace::TypeRef>::from(ns->type.asStrong())
		);
		if (!ov)
			return null;
		context.top()->impl->writeMainLine("call", ov->entry);
		return {"move top"};
	}
	return null;
}

static ATransformer::Result resolveSubfield(
	ATransformer::Context& context,
	Node::Instance const& node,
	Namespace::Instance const& ns,
	Makai::UTF8String const& sub
) {
	if (!ns)
		context.error("Symbol with this name does not exist at the given path!", node);
	if (sub.empty()) {
		return {{"move top"}, ns};
	}
	MAKAILIB_DEBUGLN_FULL("Looking for subspace '", sub, "'...");
	if (!ns->isPublic()) context.error("Symbol is not public!", node);
	if (ns->variable) {
		if (!ns->variable->exists())
			context.error(ns->variable->emptyVarError(), node);
		if (ns->variable->type->fields.contains(sub)) {
			auto const f = ns->variable->type->fields[sub];
			context.top()->impl->writeMainLine("push", ns->variable->consume(node));
			if (node->forAssignment)
				return {{"move top"}, f->scope.asStrong(), f->type.asStrong(), {}, ssize(f->id), ns->variable->type.asStrong()};
			context.top()->impl->writeMainLine("at [", f->id, "]");
			return {{f->passBy + " top"}, f->scope.asStrong(), f->type.asStrong(), {}, ssize(f->id), ns->variable->type.asStrong()};
		}
		if (ns->variable->type->scope->subspaces.contains(sub)) {
			auto const f = ns->variable->type->scope->subspaces[sub];
			if (f->function) return {.source = ns->variable->consume(node), .scope = f, .type = ns->variable->type.asStrong()};
			if (f->variable && f->variable->staticEntity) return {.source = {f->variable->consume(node)}, .scope = f, .type = f->variable->type.asStrong()};
			context.error("Invalid expression!", node);
		}
		context.error("Invalid expression!", node);
	}
	if (ns->property) {
		if (ns->property->type->fields.contains(sub)) {
			auto const f = ns->property->type->fields[sub];
			auto const [ov, isExact] = ns->property->getter->overloadFromTypes(
				Makai::List<Namespace::TypeRef>::from(ns->type.asStrong())
			);
			if (!ov)
				return {.scope = ns};
			context.top()->impl->writeMainLine("call", ov->entry);
			return {{"move top"}, ns, ov->result};
		}
		context.error("Symbol does not exist in the given scope!", node);
	}
	if (ns->type) {
		if (ns->type->scope->subspaces.contains(sub)) {
			auto const f = ns->subspaces[sub];
			if (!f->isPublic()) context.error("Symbol is not public!", node);
			if (f->function) return {.scope = f};
			if (f->variable) {
				if (f->variable->context > ExecutionContext::AV2_TCB_EC_RUNTIME)
					return {.source = {f->variable->consume(node)}, .scope = f, .type = f->variable->type.asStrong(), .direct = f->variable->value};
				if (f->variable->staticEntity)
					return {.source = {f->variable->consume(node)}, .scope = f, .type = f->variable->type.asStrong()};
			}
			context.error("Invalid expression!", node);
		}
		context.error("Symbol does not exist in the given scope!", node);
	}
	MAKAILIB_DEBUG_FULL("Available Subspaces: [ ");
	for (auto const& [name, subns]: ns->subspaces)
		MAKAILIB_DEBUG_FULL( "{", name , ":", subns->name, "} ");
	MAKAILIB_DEBUGLN_FULL("]");
	if (!ns->subspaces.contains(sub))
		context.error("Symbol does not exist in the given scope!", node);
	return {.scope = ns->subspaces[sub]};
}

static Makai::UTF8String bopName(ATransformer::Context& context, Node::Instance const& node) {
	switch (node->base.type) {
		case LTS_TT_SINGLE_QUOTE_STRING:
		case LTS_TT_DOUBLE_QUOTE_STRING:
		case LTS_TT_BACKTICK_STRING:
		case LTS_TT_FR_SINGLE_QUOTE_STRING:
		case LTS_TT_FR_DOUBLE_QUOTE_STRING:
		case LTS_TT_JP_SINGLE_QUOTE_STRING:
		case LTS_TT_JP_DOUBLE_QUOTE_STRING:
		case LTS_TT_IDENTIFIER:				return node->base.text;
		case LTS_TT_PLUS:					return "add";
		case LTS_TT_MINUS:					return "sub";
		case LTS_TT_STAR:					return "mul";
		case LTS_TT_FWD_SLASH:				return "div";
		case LTS_TT_PERCENT:				return "mod";
		case LTS_TT_COMPARE_EQUALS:			return "e";
		case LTS_TT_COMPARE_NOT_EQUALS:		return "n";
		case LTS_TT_GREATER_THAN:			return "g";
		case LTS_TT_LESS_THAN:				return "l";
		case LTS_TT_COMPARE_GREATER_EQUALS:	return "ge";
		case LTS_TT_COMPARE_LESS_EQUALS:	return "le";
		case LTS_TT_ORDER:					return "o";
		case LTS_TT_LOGIC_AND:				return "land";
		case LTS_TT_LOGIC_OR:				return "lor";
		case LTS_TT_LOGIC_XOR:				return "lxor";
		case LTS_TT_BIT_AND:				return "band";
		case LTS_TT_BIT_OR:					return "bor";
		case LTS_TT_BIT_XOR:				return "pow";
		default: context.error("Invalid/Unsupported operator!", node);
	}
	context.error("Invalid/Unsupported operator!", node);
}

static Makai::UTF8String uopName(ATransformer::Context& context, Node::Instance const& node) {
	if (node->base.text == "not") return "lnot";
	switch (node->base.type) {
		case LTS_TT_SINGLE_QUOTE_STRING:
		case LTS_TT_DOUBLE_QUOTE_STRING:
		case LTS_TT_BACKTICK_STRING:
		case LTS_TT_FR_SINGLE_QUOTE_STRING:
		case LTS_TT_FR_DOUBLE_QUOTE_STRING:
		case LTS_TT_JP_SINGLE_QUOTE_STRING:
		case LTS_TT_JP_DOUBLE_QUOTE_STRING:
		case LTS_TT_IDENTIFIER:				return node->base.text;
		case LTS_TT_PLUS:					return "nop";
		case LTS_TT_MINUS:					return "neg";
		case LTS_TT_INCREMENT:				return "inc";
		case LTS_TT_DECREMENT:				return "dec";
		case LTS_TT_LOGIC_NOT:				return "lnot";
		case LTS_TT_BIT_NOT:				return "bnot";
		default: context.error("Invalid/Unsupported operator!", node);
	}
	context.error("Invalid/Unsupported operator!", node);
}

static ATransformer::Result infixResolve(ATransformer::Context& context, Node::Instance const& node, Namespace::TypeRef const& type) {
	for (auto& [name, tok]: type->scope->subspaces)
		if (
			tok->function
		&&	tok->meta.contains("Operator")
		&&	tok->meta["Operator"]->value
		&&	tok->meta["Operator"]->value.contains("infix")
		&&	tok->meta["Operator"]->value.fetch<Makai::UTF8String>("infix", "") == bopName(context, node)
		) {
			auto const [ov, isExact] = tok->function->overloadFromTypes(Function::ArgTypes::from(type, type));
			if (!ov) continue;
			context.top()->impl->writeMainLine("call", ov->entry);
			return {{"move top"}, ov->result->scope.asStrong(), ov->result};
		}
	context.error("Invalid operator for type!", node);
}

static ATransformer::Result prefixResolve(ATransformer::Context& context, Node::Instance const& node, Namespace::TypeRef const& type) {
	for (auto& [name, tok]: type->scope->subspaces)
		if (
			tok->function
		&&	tok->meta.contains("Operator")
		&&	tok->meta["Operator"]->value
		&&	tok->meta["Operator"]->value.contains("prefix")
		&&	tok->meta["Operator"]->value.fetch<Makai::UTF8String>("prefix", "") == uopName(context, node)
		) {
			auto const [ov, isExact] = tok->function->overloadFromTypes(Function::ArgTypes::from(type));
			context.top()->impl->writeMainLine("call", ov->entry);
			return {{"move top"}, ov->result->scope.asStrong(), ov->result};
		}
	context.error("Invalid operator for type!", node);
}

static ATransformer::Result postfixResolve(ATransformer::Context& context, Node::Instance const& node, Namespace::TypeRef const& type) {
	for (auto& [name, tok]: type->scope->subspaces)
		if (
			tok->function
		&&	tok->meta.contains("Operator")
		&&	tok->meta["Operator"]->value
		&&	tok->meta["Operator"]->value.contains("postfix")
		&&	tok->meta["Operator"]->value.fetch<Makai::UTF8String>("postfix", "") == uopName(context, node)
		) {
			auto const [ov, isExact] = tok->function->overloadFromTypes(Function::ArgTypes::from(type));
			context.top()->impl->writeMainLine("call", ov->entry);
			return {{"move top"}, ov->result->scope.asStrong(), ov->result};
		}
	context.error("Invalid operator for type!", node);
}

ATransformer::~ATransformer() {}

Namespace::Instance ATransformer::Context::get(UTF8StringList const& path) {
	if (auto const ns = resolve(path))
		return ns;
	push(path);
	return scopeStack.back();
}

Namespace::Instance ATransformer::Context::declare(UTF8StringList const& path) {
	push(path);
	return scopeStack.back();
}

Namespace::Instance ATransformer::Context::fetch(UTF8StringList const& path, Node::Instance const& base) {
	if (auto const ns = resolve(path))
		return ns;
	error("Symbol does not exist!", base);
}

Namespace::Instance ATransformer::Context::fetch(Node::Instance const& nodePath) {
	return fetch(pathOf(nodePath), nodePath);
}

Makai::UTF8StringList ATransformer::Context::pathOf(UTF8String const& path) {
	return path.split(UTF8Char{'/'}).sliced(1);
}

Makai::UTF8StringList ATransformer::Context::pathOf(Node::Instance const& node) {
	if (!node)
		return Makai::UTF8StringList();
	// CPP::Debug::breakpoint();
	MAKAILIB_DEBUGLN_FULL("NODE_ADDR_", usize(node.asStrong()));
	if (node->content == Node::Content::AV2_TANC_NAME) {
		MAKAILIB_DEBUGLN_FULL("------ Left:", node->value.getString());
		return Makai::UTF8StringList::from(node->value.getString());
	}
	else if (!node->isPathOrName())
		Context::error("This is not a valid path!", node);
	Makai::UTF8StringList path;
	if (node->rightSide)
		Context::error("This is not a valid path!", node->rightSide);
	if (node->leftSide)
		path.appendBack(pathOf(node->leftSide));
	MAKAILIB_DEBUGLN_FULL("------ Right:", node->value.getString());
	path.appendBack(pathOf(node->value.getString()));
	MAKAILIB_DEBUG_FULL("Path: ");
	for (auto& name: path)
		MAKAILIB_DEBUG_FULL("/", name);
	MAKAILIB_DEBUG_FULL("\n");
	return copy(path);
}

Makai::KeyValuePair<Makai::UTF8StringList, Namespace::Instance>
ATransformer::resolve(Context& context, Node::Instance const& node) const {
	return resolve(context, node, allowPaths);
}

Makai::KeyValuePair<Makai::UTF8StringList, Namespace::Instance>
ATransformer::resolve(Context& context, Node::Instance const& node, bool allowPaths) {
	auto const path = Context::pathOf(node);
	if (!allowPaths && path.size() > 1)
		context.error("Path declarations are forbidden in this context!", node);
	auto scope = context.resolve(path);
	return {path, scope};
}

Makai::UTF8StringList ATransformer::Context::createStringAlias(UTF8StringList const& name, UTF8StringList const& str) {
	root->impl->writePreLine("@const __" + name, "= str", str);
	return "#str:__" + name;
}

Makai::UTF8StringList ATransformer::Context::createByteAlias(UTF8StringList const& name, Bytes<> const& bin) {
	auto const bv = "bin \"" + Makai::Convert::toBase<Makai::Convert::Base::CB_BASE64>(node->value.getBytes()) + "\"";
	root->impl->writePreLine("@const __" + name, "=", bv);
	return "#bin:__" + node->name();
}

bool ATransformer::Result::isCopied() const {
	return source && Makai::Regex::contains(*source, R"re(^val(ue)?)re");
}

bool ATransformer::Result::isStackTop() const {
	return source && Makai::Regex::contains(*source, R"re(stack\[\-0\]|top)re");
}

bool ATransformer::Result::isDiscardable() const {
	return type && type->flags.hasNoResult;
}

bool ATransformer::Result::shouldBePushed() const {
	return source && !isDiscardable() && !isStackTop();
}

Namespace::Instance ATransformer::Context::nearestVarScope() const {
	for (auto& sco: Range::reverse(scopeStack)) {
		if (!sco) continue;
		if (sco->isPureNamespace() && sco->declaredAsNamespace) continue;
		return sco;
	}
	return root;
}

ATransformer::Result VariableDecl::transform(Context& context, Node::Instance const& node) {
	auto path = context.pathOf(node->leftSide);
	auto const parent = context.nearestVarScope();
	if (context.top()->resolve(path))
		context.error("Redeclaration of previously-declared symbol!", node->leftSide);
	auto const scope = context.declare(path);
	auto& var = *(scope->variable = scope->variable.create());
	parent->impl->writeMainLine("decl 1");
	var.name = scope->name;
	var.parentScope = parent.asWeak();
	var.id = parent->varc++;
	var.scope = scope.asWeak();
	TypeRequest t;
	if (node->templateDecl) {
		var.declaration = node;
		scope->declaration = node;
		return {{"ref " + var.getSource()}, scope};
	}
	if (node->middle)
		var.type = t.transform(context, node->middle).type.asWeak();
	Makai::Data::Value direct;
	if (node->rightSide) {
		var.fill();
		Expression expr;
		auto const tmp = context.declare(UTF8StringList::from("<init>" + node->name()));
	 	auto const result = expr.transform(context, node->rightSide);
		if (result.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->rightSide);
		if (result.source)
			tmp->impl->writeMainLine("copy", *result.source, "->", var.getSource());
		else context.error("Expected value here!", node->rightSide);
		if (!result.shouldBePushed())
			context.top()->impl->writeMainLine("pop");
		context.pop(1);
		MAKAILIB_DEBUGLN_FULL("Direct Value = ", result.direct.toString());
		var.value = result.direct;
		var.initializer = tmp;
		var.defaulted = true;
		if (!var.type)
			var.type = result.type.asWeak();
	} else var.hasValue = false;
	context.pop(path.size());
	if (!var.type)
		context.error("[" + Makai::toString(__LINE__) + "]::INTERNAL_ERROR -> Variable has lost its type!", node);
	else if (var.type->flags.hasNoResult)
		context.error("Variables cannot have discardable types!", node);
	else if (var.type->name == "::meta")
		context.error("This type is only usable in compilation!", node);
	var.ffi = Variable::FFIRemap::from(var.type.asStrong());
	return {{"ref " + var.getSource()}, scope, var.type.asStrong(), direct};
}

ATransformer::Result Aliasing::transform(Context& context, Node::Instance const& node) {
	// Dear past me: What the fuck is this?
	auto const name = context.pathOf(node->leftSide);
	if (node->templateDecl) {
		auto const scope = context.declare(name);
		scope->declaration = node;
		scope->state = context.scopeStack;
		context.pop(name.size());
		return {.scope = scope};
	}
	auto scope = context.getExpression(node->rightSide).scope;
	if (!scope)
		context.error("Requested symbol scope does not exist!", node->rightSide);
	if (node->rightSide) {
		if (context.parent()->resolve(name))
			context.error("Symbol with this name already exists in the current scope!", node->leftSide);
		auto const tmp = context.declare(name);
		context.parent()->subspaces[name.back()] = scope;
		context.pop(name.size());
	} else {
		if (context.parent()->resolve(UTF8StringList::from(scope->name)))
			context.error("Symbol with this name already exists in the current scope!", node->leftSide);
		auto const tmp = context.declare(UTF8StringList::from(scope->name));
		context.parent()->subspaces[scope->name] = scope;
		context.pop(1);
	}
	return {.scope = scope};
}

ATransformer::Result Using::transform(Context& context, Node::Instance const& node) {
	auto scope = context.getExpression(node->leftSide).scope;
	if (!scope)
		context.error("Namespace does not exist!", node->leftSide);
	if (!scope->isPureNamespace())
		context.error("Scope is not a pure namespace!", node->leftSide);
	for (auto& [name, mem]: scope->subspaces) {
		if (!context.top()->subspaces.contains(name)) {
			MAKAILIB_DEBUGLN_FULL("Adding ", name, "...");
			context.top()->subspaces[name] = mem;
		}
	}
	return {.scope = scope};
}

ATransformer::Result StructureDecl::transform(Context& context, Node::Instance const& node) {
	if (!node->leftSide)
		context.error("Expected declaration name here!");
	auto const name = context.pathOf(node->leftSide);
	if (context.top()->subspaces.contains(name.front()))
		context.error("Symbol with this name already exists in the current scope!", node->leftSide);
	auto const scope = context.declare(name);
	auto& type = *(scope->type = scope->type.create());
	auto const rett = Result{.scope = scope, .type = scope->type, .mayBeEmpty = false};
	type.scope = scope.asWeak();
	type.node = node;
	type.name = "__" + name.join("_") + node->name();
	type.pureName = name.back();
	if (node->templateDecl) {
		context.pop(name.size());
		type.flags.isGeneric = true;
		type.declaration = node;
		scope->declaration = node;
		scope->state = context.scopeStack;
		return rett;
	}
	if (node->middle) {
		auto const base = context.getType(node->middle).type;
		if (!base)
			context.error("No type with this name exists!", node->middle);
		type.base = base;
		violate<uint64>(type.flags) |= bitcast<uint64>(base->flags);
		type.flags.isBasic = false;
		type.fields.append(base->fields);
		type.methods.append(base->methods);
		for (auto& [name, method]: base->methods) {
			auto& ns = *(type.scope->subspaces[name] = new Namespace);
			ns.function = method;
		}
		scope->varc += base->scope->varc;
	}
	auto const initer = "__init_" + name.join("_") + node->name();
	List<Node::Instance> fields;
	List<Node::Instance> methods;
	List<Node::Instance> properties;
	Makai::Function<bool(Node::Instance const&, Node::Instance const&)> evalDecl;
	evalDecl = [&] (Node::Instance const& node, Node::Instance const& root) -> bool {
		if (node->content == Node::Content::AV2_TANC_DECLARATION) {
			if (node->base.type == LTS_TT_NAMESPACE_RESOLVE) {
				MAKAILIB_DEBUGLN_FULL("  > Function");
				methods.pushBack(root);
			} else if (
				node->base.type == LTS_TT_COLON
			or	node->base.type == LTS_TT_DECLARE
			or	node->base.type == LTS_TT_ASSIGN
			) {
				MAKAILIB_DEBUGLN_FULL("  > Field");
				fields.pushBack(root);
			} else if (node->base.text == "prop") {
				MAKAILIB_DEBUGLN_FULL("  > Property");
				properties.pushBack(root);
			}
			else if (
				node->base.text == "struct"
			or	node->base.text == "trait"
			or	node->base.text == "kind"
			) {
				context.getExpression(root);
			} else context.error("Invalid declaration inside structure declaration!", node);
		} else if (node->content == Node::Content::AV2_TANC_ATTRIBUTE) {
			return evalDecl(node->rightSide, root);
		} else if (node->content == Node::Content::AV2_TANC_ALIAS) {
			context.getExpression(root);
		} else return false;
		return true;
	};
	scope->subspaces["Self"] = scope;
	if (type.base)
		scope->subspaces["Base"] = type.base->scope.asStrong();
	MAKAILIB_DEBUGLN_FULL("struct {");
	List<Node::Instance> doItLater;
	for (auto& entry: node->rightSide->children)
		if (!evalDecl(entry, entry))
			doItLater.pushBack(entry);
	MAKAILIB_DEBUGLN_FULL("}");
	List<Namespace::VariableRef> defaulted;
	List<Namespace::VariableRef> statics;
	List<Namespace::Instance> privates;
	List<Namespace::Instance> protecteds;
	scope->type->def = TypeDecl::Definition::AV2_TCTD_STRUCT;
	scope->type->flags.isStructure = true;
	MAKAILIB_DEBUGLN_FULL("Parsing fields...");
	MAKAILIB_DEBUGLN_FULL("Field count: ", fields.size());
	auto bsz = some<u64>(0);
	for (auto const& [field, id]: Range::expand(fields)) {
		auto const decl = context.getExpression(field);
		auto& var = *decl.scope->variable;
		var.fieldOf = scope->type.asWeak();
		type.fields[var.name] = decl.scope->variable;
		scope->subspaces[var.name] = decl.scope;
		MAKAILIB_DEBUGLN_FULL("Field: ", var.name);
		var.id = id;
		if (var.type->byteSize && bsz)
			bsz = *bsz + *var.type->byteSize;
		else bsz = null;
		if (var.scope->isPrivate())
			privates.pushBack(var.scope.asStrong());
		else if (var.scope->isProtected())
			protecteds.pushBack(var.scope.asStrong());
		if (var.staticEntity)
			statics.pushBack(var.scope->variable);
		var.scope->makePublic();
	}
	type.byteSize = bsz;
	context.pop(name.size());
	context.registerType(scope);
	auto implName = name;
	implName.back() = "::IMPL__" + implName.back();
	auto const implScope = context.declare(implName);
	implScope->subspaces["Self"] = scope;
	if (type.base)
		implScope->subspaces["Base"] = type.base->scope.asStrong();
	MAKAILIB_DEBUGLN_FULL("Parsing methods...");
	MAKAILIB_DEBUGLN_FULL("Method count: ", methods.size());
	for (auto& method: methods) {
		auto const decl = context.getExpression(method);
		auto& fn = *decl.scope->function;
		for (auto& ov: fn.current) {
			if (!ov->staticEntity && (ov->arguments.empty() or ov->arguments[0]->type != scope->type))
				context.error("Missing appropriate [this] parameter!", method);
			if (!ov->staticEntity)
				ov->methodOf = scope->type.asWeak();
			if (ov->constructor)
				type.constructors.pushBack(ov);
		}
		if (decl.scope->isPrivate())
			privates.pushBack(decl.scope.asStrong());
		else if (decl.scope->isProtected())
			protecteds.pushBack(decl.scope.asStrong());
		decl.scope->makePublic();
		if (scope->subspaces.contains(fn.name))
			context.error("Symbol with this name already exists!", method);
		type.methods[fn.name] = decl.scope->function;
		scope->subspaces[fn.name] = decl.scope;
	}
	MAKAILIB_DEBUGLN_FULL("Parsing properties...");
	MAKAILIB_DEBUGLN_FULL("Property count: ", properties.size());
	for (auto& property: properties) {
		auto const decl = context.getExpression(property);
		auto& prop = *decl.scope->property;
		if (prop.getter) {
			auto& fn = *prop.getter;
			fn.name += "_" + prop.name + node->name();
			for (auto& ov: fn.current) {
				if (!ov->staticEntity && (ov->arguments.empty() or ov->arguments[0]->type != scope->type))
					context.error("Missing appropriate [this] parameter!", property);
				if (!ov->staticEntity)
					ov->methodOf = scope->type.asWeak();
			}
			if (decl.scope->isPrivate())
				privates.pushBack(decl.scope.asStrong());
			else if (decl.scope->isProtected())
				protecteds.pushBack(decl.scope.asStrong());
			decl.scope->makePublic();
			if (scope->subspaces.contains(fn.name))
				context.error("Symbol with this name already exists!", property);
		}
		if (prop.setter) {
			auto& fn = *prop.setter;
			fn.name += "_" + prop.name + node->name();
			for (auto& ov: fn.current) {
				if (!ov->staticEntity && (ov->arguments.empty() or ov->arguments[0]->type != scope->type))
					context.error("Missing appropriate [this] parameter!", property);
				if (!ov->staticEntity)
					ov->methodOf = scope->type.asWeak();
				if (ov->scope->isPrivate())
					privates.pushBack(ov->scope.asStrong());
				else if (ov->scope->isProtected())
					protecteds.pushBack(ov->scope.asStrong());
				ov->scope->makePublic();
			}
			if (decl.scope->isPrivate())
				privates.pushBack(decl.scope.asStrong());
			else if (decl.scope->isProtected())
				protecteds.pushBack(decl.scope.asStrong());
			decl.scope->makePublic();
			if (scope->subspaces.contains(fn.name))
				context.error("Symbol with this name already exists!", property);
		}
		if (scope->subspaces.contains(prop.name))
			context.error("Symbol with this name already exists!", property);
		prop.fieldOf = scope->type.asWeak();
		type.methods[prop.name] = decl.scope->function;
		scope->subspaces[prop.name] = decl.scope;
	}
	for (auto& entry: doItLater)
		context.getExpression(entry);
	context.pop(implName.size());
	for (auto& scope: privates)
		scope->makePrivate();
	for (auto& scope: protecteds)
		scope->makeProtected();
	if (privates.size()) type.explicitNew = true;
	scope->subspaces["Self"] = null;
	scope->subspaces["Base"] = null;
	return rett;
}

ATransformer::Result TraitDecl::transform(Context& context, Node::Instance const& node) {
	if (!node->leftSide)
		context.error("Expected declaration name here!");
	auto const name = context.pathOf(node->leftSide);
	if (context.top()->subspaces.contains(name.front()))
		context.error("Symbol with this name already exists in the current scope!", node->leftSide);
	auto const scope = context.declare(name);
	auto& trait = *(scope->trait = scope->trait.create());
	auto const rett = Result{.scope = scope, .mayBeEmpty = false};
	List<Node::Instance> methods;
	List<Node::Instance> properties;
	Makai::Function<bool(Node::Instance const&, Node::Instance const&)> evalDecl;
	evalDecl = [&] (Node::Instance const& node, Node::Instance const& root) -> bool {
		if (node->content == Node::Content::AV2_TANC_DECLARATION) {
			if (
				node->base.type == LTS_TT_COLON
			or	node->base.type == LTS_TT_DECLARE
			or	node->base.type == LTS_TT_ASSIGN
			) context.error("Invalid declaration inside trait declaration!", node);
		} else if (node->content == Node::Content::AV2_TANC_ATTRIBUTE) {
			return evalDecl(node->rightSide, root);
		} else return false;
		return true;
	};
	if (node->templateDecl) {
		context.pop(name.size());
		trait.declaration = node;
		scope->declaration = node;
		scope->state = context.scopeStack;
		return rett;
	}
	List<Node::Instance> doItLater;
	for (auto& entry: node->rightSide->children)
		if (!evalDecl(entry, entry))
			doItLater.pushBack(entry);
	List<Namespace::Instance> privates;
	List<Namespace::Instance> protecteds;
	MAKAILIB_DEBUGLN_FULL("Parsing methods...");
	MAKAILIB_DEBUGLN_FULL("Method count: ", methods.size());
	auto implName = name;
	implName.back() = "::IMPL__" + implName.back();
	auto const implScope = context.declare(implName);
	scope->type = scope->subspaces["Self"]->type;
	implScope->subspaces["Self"] = scope->subspaces["Self"];
	auto& type = *scope->type;
	auto tscope = type.scope;
	for (auto& method: methods) {
		auto const decl = context.getExpression(method);
		auto& fn = *decl.scope->function;
		for (auto& ov: fn.current) {
			if (!ov->staticEntity && (ov->arguments.empty() or ov->arguments[0]->type != scope->type))
				context.error("Missing appropriate [this] parameter!", method);
			if (!ov->staticEntity)
				ov->methodOf = tscope->type.asWeak();
			if (ov->constructor)
				type.constructors.pushBack(ov);
		}
		if (decl.scope->isPrivate())
			privates.pushBack(decl.scope.asStrong());
		else if (decl.scope->isProtected())
			protecteds.pushBack(decl.scope.asStrong());
		decl.scope->makePublic();
		if (tscope->subspaces.contains(fn.name) && !tscope->subspaces[fn.name]->function)
			context.error("Symbol with this name already exists!", method);
		type.methods[fn.name] = decl.scope->function;
		tscope->subspaces[fn.name] = decl.scope;
	}
	MAKAILIB_DEBUGLN_FULL("Parsing properties...");
	MAKAILIB_DEBUGLN_FULL("Property count: ", properties.size());
	for (auto& property: properties) {
		auto const decl = context.getExpression(property);
		auto& prop = *decl.scope->property;
		if (prop.getter) {
			auto& fn = *prop.getter;
			fn.name += "_" + prop.name + node->name();
			for (auto& ov: fn.current) {
				if (!ov->staticEntity && (ov->arguments.empty() or ov->arguments[0]->type != scope->type))
					context.error("Missing appropriate [this] parameter!", property);
				if (!ov->staticEntity)
					ov->methodOf = scope->type.asWeak();
			}
			if (decl.scope->isPrivate())
				privates.pushBack(decl.scope.asStrong());
			else if (decl.scope->isProtected())
				protecteds.pushBack(decl.scope.asStrong());
			decl.scope->makePublic();
			if (tscope->subspaces.contains(fn.name))
				context.error("Symbol with this name already exists!", property);
		}
		if (prop.setter) {
			auto& fn = *prop.setter;
			fn.name += "_" + prop.name + node->name();
			for (auto& ov: fn.current) {
				if (!ov->staticEntity && (ov->arguments.empty() or ov->arguments[0]->type != tscope->type))
					context.error("Missing appropriate [this] parameter!", property);
				if (!ov->staticEntity)
					ov->methodOf = tscope->type.asWeak();
				if (ov->scope->isPrivate())
					privates.pushBack(ov->scope.asStrong());
				else if (ov->scope->isProtected())
					protecteds.pushBack(ov->scope.asStrong());
				ov->scope->makePublic();
			}
			if (decl.scope->isPrivate())
				privates.pushBack(decl.scope.asStrong());
			else if (decl.scope->isProtected())
				protecteds.pushBack(decl.scope.asStrong());
			decl.scope->makePublic();
			if (tscope->subspaces.contains(fn.name))
				context.error("Symbol with this name already exists!", property);
		}
		if (tscope->subspaces.contains(prop.name))
			context.error("Symbol with this name already exists!", property);
		prop.fieldOf = tscope->type.asWeak();
		type.methods[prop.name] = decl.scope->function;
		tscope->subspaces[prop.name] = decl.scope;
	}
	for (auto& entry: doItLater)
		context.getExpression(entry);
	context.pop(implName.size());
	for (auto& scope: privates)
		scope->makePrivate();
	for (auto& scope: protecteds)
		scope->makeProtected();
	return rett;
}

ATransformer::Result EnumDecl::transform(Context& context, Node::Instance const& node) {
	if (!node->leftSide)
		context.error("Expected declaration name here!");
	auto const name = context.pathOf(node->leftSide);
	if (context.top()->subspaces.contains(name.front()))
		context.error("Symbol with this name already exists in the current scope!", node->leftSide);
	auto const scope = context.declare(name);
	auto& type = *(scope->type = scope->type.create());
	if (node->middle) {
		auto const base = context.getType(node->middle).type;
		if (!base)
			context.error("No type with this name exists!", node->middle);
		if (!base->flags.isBasic)
			context.error("Enums can only derive from integers!", node->middle);
		if (!Core::isInteger(*base->basic))
			context.error("Enums can only derive from integers!", node->middle);
		type.base = base;
	} else type.base = context.basicType("int64");
	scope->subspaces["Self"] = scope;
	scope->subspaces["Base"] = type.base->scope.asStrong();
	MAKAILIB_DEBUGLN_FULL("Integer type is ", type.base->name);
	type.flags.isEnum = true;
	type.flags.isValueType = true;
	type.flags.isCopyable = true;
	type.flags.isStructure = false;
	List<Node::Instance> fields;
	List<Node::Instance> methods;
	Makai::Function<void(Node::Instance const&, Node::Instance const&)> evalDecl;
	evalDecl = [&] (Node::Instance const& node, Node::Instance const& root) {
		if (node->content == Node::Content::AV2_TANC_DECLARATION) {
			if (node->base.type == LTS_TT_NAMESPACE_RESOLVE) {
				MAKAILIB_DEBUGLN_FULL("  > Function");
				methods.pushBack(root);
			} else context.error("Invalid declaration inside enum declaration!", node);
		} else if (node->content == Node::Content::AV2_TANC_ATTRIBUTE) {
			evalDecl(node->rightSide, root);
		} else if (
			node->content == Node::Content::AV2_TANC_ASSIGNMENT
		or	node->content == Node::Content::AV2_TANC_NAME
		) {
				fields.pushBack(root);
		} else context.error("Invalid expression inside enum declaration!", node);
	};
	MAKAILIB_DEBUGLN_FULL("struct {");
	for (auto& entry: node->rightSide->children)
		evalDecl(entry, entry);
	MAKAILIB_DEBUGLN_FULL("}");
	type.scope = scope.asWeak();
	type.node = node;
	type.name = "__" + name.join("_") + node->name();
	List<Namespace::VariableRef> defaulted;
	List<Namespace::VariableRef> statics;
	scope->type->def = TypeDecl::Definition::AV2_TCTD_ENUM;
	scope->type->flags.isStructure = true;
	MAKAILIB_DEBUGLN_FULL("Parsing fields...");
	MAKAILIB_DEBUGLN_FULL("Field count: ", fields.size());
	int64 defx = 0;
	for (auto const& [field, id]: Range::expand(fields)) {
		if (field->rightSide) {
			auto const vx = context.getExpression(field->rightSide);
			if (!vx.direct.isInteger())
				context.error("Expected direct integer here!", field->rightSide);
			defx = vx.direct.getSigned();
			if (defx < 0 && Core::isUnsigned(type.base->basic))
				context.error("Cannot store negative values in unsigned integers!", field->rightSide);
		}
		auto const varName = (field->base.type == LTS_TT_ASSIGN) ? context.pathOf(field->leftSide) : context.pathOf(field);
		auto const varScope = context.declare(varName);
		auto& var = *(varScope->variable = varScope->variable.create());
		var.value = defx++;
		var.context = ExecutionContext::AV2_TCB_EC_COMPILE;
		var.type = scope->type;
		context.pop(varName.size());
	}
	context.pop(name.size());
	context.registerType(scope);
	auto implName = name;
	implName.back() = "::IMPL__" + implName.back();
	auto const implScope = context.declare(implName);
	implScope->subspaces["Self"] = scope;
	implScope->subspaces["Base"] = type.base->scope.asStrong();
	MAKAILIB_DEBUGLN_FULL("Parsing methods...");
	MAKAILIB_DEBUGLN_FULL("Method count: ", methods.size());
	for (auto& method: methods) {
		auto const decl = context.getExpression(method);
		auto& fn = *decl.scope->function;
		for (auto& ov: fn.current) {
			if (!ov->staticEntity && (ov->arguments.empty() or ov->arguments[0]->type != scope->type))
				context.error("Missing appropriate [this] parameter!", method);
			if (!ov->staticEntity)
				ov->methodOf = scope->type.asWeak();
		}
		if (scope->subspaces.contains(fn.name))
			context.error("Symbol with this name already exists!", method);
		scope->subspaces[fn.name] = decl.scope;
	}
	context.pop(1);
	scope->subspaces["Self"] = null;
	scope->subspaces["Base"] = null;
	return {};
}

ATransformer::Result Return::transform(Context& context, Node::Instance const& node) {
	Expression expr;
	auto const val = expr.transform(context, node->leftSide);
	if (context.functionStack.size()) {
		auto deferred = context.functionStack.back()->scope->deferred;
		while (deferred.size())
			context.getExpression(deferred.popBack());
	}
	if (!val.source) {
		context.top()->impl->writeMainLine("ret");
		return {.mayBeEmpty = true};
	}
	if (val.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->leftSide);
	if (val.shouldBePushed())
		context.top()->impl->writeMainLine("push", *val.source);
	else if (val.isStackTop() && val.isCopied()) {
		context.top()->impl->writeMainLine("copy", *val.source, "-> top");
	}
	if (node->base.text == "return")
		context.top()->impl->writeMainLine("ret");
	if (node->base.text == "error") {
		if (!(val.type && val.type->basic == Core::BasicType::AV2_BT_STRING))
			context.error("Expected string value here!", node->leftSide);
		context.top()->impl->writeMainLine("error");
	}
	return {{"move top"}, val.scope, val.type, {}, val.likelihood, nullptr, val.mayBeEmpty, val.spreaded, val.endOfBlock};
}

ATransformer::Result Exit::transform(Context& context, Node::Instance const& node) {
	if (node->base.text == "exit") {
		if (context.functionStack.size()) {
			auto deferred = context.functionStack.back()->scope->deferred;
			while (deferred.size())
				context.getExpression(deferred.popBack());
		}
		context.top()->impl->writeMainLine("ret");
	}
	else if (node->base.text == "halt")
		context.top()->impl->writeMainLine("stop");
	else if (
		node->base.text == "break"
	||	node->base.text == "continue"
	) return context.transform<LoopBreak>(node);
	else context.error("Invalid/Unsupported expression!");
	return {.mayBeEmpty = node->base.text == "exit"};
}

ATransformer::Result Block::transform(Context& context, Node::Instance const& node) {
	ATransformer::Result result;
	context.top()->impl->writeMainLine("begin");
	context.top()->impl->writeMainLine("@target", context.top()->entryLabel(), ":");
	for (auto const& child: node->children) {
		result = context.getExpression(child);
		if (result.scope && result.scope->variable) {
			context.top()->impl->writeMainLine(result.scope->impl->toString());
			if (!result.scope->variable->initializer)		continue;
			if (context.nearestVarScope() == context.root)	continue;
			context.top()->impl->writeMainLine(result.scope->variable->initializer->impl->toString());
			result.scope->variable->initializer = null;
		}
		if (result.endOfBlock) break;
	}
	context.top()->impl->writeMainLine("@target", context.top()->exitLabel(), ":");
	while (context.top()->deferred.size()) {
		context.getExpression(context.top()->deferred.popBack());
		if (context.functionStack.size())
			context.functionStack.back()->scope->deferred.popBack();
		if (context.loopStack.size())
			context.loopStack.back()->deferred.popBack();
	}
	context.top()->impl->writeMainLine("end");
	return result;
}

ATransformer::Result SubExpression::transform(Context& context, Node::Instance const& node) {
	ATransformer::Result result;
	for (auto const& child: node->children) {
		result = context.getExpression(child);
		if (result.scope && result.scope->variable) {
			context.top()->impl->writeMainLine(result.scope->impl->toString());
			if (!result.scope->variable->initializer)		continue;
			if (context.nearestVarScope() == context.root)	continue;
			context.top()->impl->writeMainLine(result.scope->variable->initializer->impl->toString());
			result.scope->variable->initializer = null;
		}
		if (result.endOfBlock) break;
	}
	return result;
}

static Namespace::TypeRef directName(ATransformer::Context& context, Makai::Data::Value::Kind const& type) {
	switch (type) {
		case Makai::Data::Value::Kind::DVK_BOOLEAN:		return context.basicType("bool");
		case Makai::Data::Value::Kind::DVK_SIGNED:		return context.basicType("int64");
		case Makai::Data::Value::Kind::DVK_UNSIGNED:	return context.basicType("uint64");
		case Makai::Data::Value::Kind::DVK_REAL:		return context.basicType("float64");
		case Makai::Data::Value::Kind::DVK_VECTOR:		return context.basicType("vector");
		case Makai::Data::Value::Kind::DVK_STRING:		return context.basicType("string");
		case Makai::Data::Value::Kind::DVK_BYTES:		return context.basicType("bytes");
		default: return {};
	}
}

template<class T>
static Makai::Data::Value uopDirectResolveEX(T const& v, Token const& tok) {
	if constexpr (Makai::Type::Integer<T>) {
		switch (tok.type) {
			case LTS_TT_BIT_NOT: if constexpr (Makai::Type::Equal<T, bool>) return !v; else return ~v;
			default: break;
		}
	}
	if constexpr (Makai::Type::Number<T>) {
		if (tok.type == LTS_TT_IDENTIFIER) {
			auto const id = tok.text;
			if (id == "sin")	return Makai::Math::sin<double>(v);
			if (id == "cos")	return Makai::Math::cos<double>(v);
			if (id == "tan")	return Makai::Math::tan<double>(v);
			if (id == "asin")	return asin(v);
			if (id == "acos")	return acos(v);
			if (id == "atan")	return atan(v);
			if (id == "sinh")	return sinh(v);
			if (id == "cosh")	return cosh(v);
			if (id == "tanh")	return tanh(v);
			if (id == "log2")	return Makai::Math::log2<double>(v);
			if (id == "log10")	return Makai::Math::log10<double>(v);
			if (id == "ln")		return Makai::Math::log<double>(v);
			if (id == "sqrt")	return Makai::Math::sqrt<double>(v);
		} else switch (tok.type) {
			case LTS_TT_LOGIC_NOT:	return !v;
			default: break;
		}
	}
	if (tok.type == LTS_TT_IDENTIFIER) {
		auto const id = tok.text;
		if (id == "inv") return 1.0 / v;
		if (id == "copy") return v;
		if (id == "move") return v;
		if (id == "ref") return v;
		if (id == "sizeof") return sizeof(v);
		if (id == "countof") return Makai::Data::Value(v).size();
	} else switch (tok.type) {
		case LTS_TT_INCREMENT:	return v + 1;
		case LTS_TT_DECREMENT:	return v - 1;
		case LTS_TT_PLUS:		return v * 1;
		case LTS_TT_MINUS:		return v * (-1);
		default: break;
	}
	return {};
}

static Makai::Data::Value uopDirectResolve(Makai::Data::Value const& v, Token const& tok) {
	switch (v.type()) {
		case Makai::Data::Value::Kind::DVK_BOOLEAN:		return uopDirectResolveEX(v.getBoolean(),	tok);
		case Makai::Data::Value::Kind::DVK_SIGNED:		return uopDirectResolveEX(v.getSigned(),	tok);
		case Makai::Data::Value::Kind::DVK_UNSIGNED:	return uopDirectResolveEX(v.getUnsigned(),	tok);
		case Makai::Data::Value::Kind::DVK_REAL:		return uopDirectResolveEX(v.getReal(),		tok);
		case Makai::Data::Value::Kind::DVK_VECTOR:		return uopDirectResolveEX(v.getVector(),	tok);
		default: return {};
	}
}

template<class T>
static Makai::Data::Value bopDirectResolveEX(T const& a, T const& b, Token const& tok) {
	if constexpr (Makai::Type::Number<T>)
		MAKAILIB_DEBUGLN_FULL("Operands <", Makai::String(Makai::nameof<T>()), "> :: [", a, ", ", b, "] -> [", tok.text, "]");
	if constexpr (Makai::Type::Equal<T, bool>) {
		switch (tok.type) {
			case LTS_TT_BIT_AND:	return a && b;
			case LTS_TT_BIT_OR:		return a || b;
			case LTS_TT_BIT_XOR:	return a != b;
			default: break;
		}
	}
	if constexpr (Makai::Type::Integer<T>) {
		switch (tok.type) {
			case LTS_TT_BIT_AND:		return a & b;
			case LTS_TT_BIT_OR:			return a | b;
			case LTS_TT_BIT_XOR:		return a ^ b;
			case LTS_TT_LOGIC_AND:		return a && b;
			case LTS_TT_LOGIC_OR:		return a || b;
			case LTS_TT_LOGIC_XOR:		return bool(a) != bool(b);
			case LTS_TT_MODULO:			return a % b;
			default: break;
		}
	}
	if constexpr (Makai::Type::Number<T>) {
		if (tok.type == LTS_TT_IDENTIFIER) {
			auto const id = tok.text;
			if (id == "atan")	return Makai::Math::atan2<double>(a, b);
			if (id == "pow")	return Makai::Math::pow<double>(a, b);
		} else switch (tok.type) {
			case LTS_TT_MODULO:	return Makai::Math::mod<double>(a, b);
			default: break;
		}
	}
	if (tok.type == LTS_TT_IDENTIFIER) {
	} else switch (tok.type) {
		case LTS_TT_INCREMENT:				return a + 1;
		case LTS_TT_DECREMENT:				return a - 1;
		case LTS_TT_PLUS:					return a + b;
		case LTS_TT_MINUS:					return a - b;
		case LTS_TT_STAR:					return a * b;
		case LTS_TT_DIVIDE:					return a / b;
		case LTS_TT_LESS_THAN:				return a < b;
		case LTS_TT_GREATER_THAN:			return a < b;
		case LTS_TT_COMPARE_GREATER_EQUALS:	return a >= b;
		case LTS_TT_COMPARE_LESS_EQUALS:	return a <= b;
		case LTS_TT_COMPARE_EQUALS:			return a == b;
		case LTS_TT_COMPARE_NOT_EQUALS:		return a != b;
		case LTS_TT_ORDER:					return Makai::ValueOrder(a <=> b).order();
		default: break;
	}
	return {};
}

static Makai::Data::Value bopDirectResolve(Makai::Data::Value const& a, Makai::Data::Value const& b, Token const& tok) {
	switch ((a.type() > b.type() ? a.type() : b.type())) {
		case Makai::Data::Value::Kind::DVK_BOOLEAN:		return bopDirectResolveEX(a.getBoolean(),	b.getBoolean(),		tok);
		case Makai::Data::Value::Kind::DVK_UNSIGNED:	return bopDirectResolveEX(a.getUnsigned(),	b.getUnsigned(),	tok);
		case Makai::Data::Value::Kind::DVK_SIGNED:		return bopDirectResolveEX(a.getSigned(),	b.getSigned(),		tok);
		case Makai::Data::Value::Kind::DVK_REAL:		return bopDirectResolveEX(a.getReal(),		b.getReal(),		tok);
		case Makai::Data::Value::Kind::DVK_VECTOR:		return bopDirectResolveEX(a.getVector(),	b.getVector(),		tok);
		default: {
			if (a.isString() && b.isString() && tok.type == LTS_TT_PLUS)
				return a.getString() + b.getString();
			return {};
		}
	}
}

static ssize likelihoodOf(Node::Instance const& node) {
	switch (node->base.type) {
		case LTS_TT_INCREMENT:
		case LTS_TT_LOGIC_OR: return 1;
		case LTS_TT_DECREMENT:
		case LTS_TT_LOGIC_AND: return -1;
		case LTS_TT_STREAM_INSERT: return 1;
		case LTS_TT_STREAM_EXTRACT: return -1;
		default: [[likely]] return 0;
	}
}

ATransformer::Result PrefixExpression::transform(Context& context, Node::Instance const& node) {
	if (node->base.text == "typeof")
		return context.transform<TypeCountSizeOf>(node);
	if (
		node->base.text == "return"
	or	node->base.text == "error"
	)
		return context.transform<Return>(node);
	Expression expr;
	auto val = expr.transform(context, node->leftSide);
	if (val.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->leftSide);
	if (
		node->base.text == "likely"
	||	node->base.text == "unlikely"
	) {
		val.likelihood = node->base.text == "likely" ? +1 : -1;
		return val;
	}
	if (!val.source)
		context.error("Invalid expression (Does not result in a value)!", node->leftSide);
	if (val.isCompilable() && node->base.text != "typeof") {
		auto const result = uopDirectResolve(val.direct, node->base);
		MAKAILIB_DEBUGLN_FULL("Operation (UOP) :: ", node->base.text, " ", val.direct.toString(), " = ", result.toString());
		if (!result.isUndefined())
			return {{result.toString() + " " + directName(context, result.type())->basicNumberName()}, val.scope, directName(context, result.type()), result, val.likelihood + likelihoodOf(node)};
	}
	if (
		node->base.text == "copy"
	||	node->base.text == "ref"
	||	node->base.text == "move"
	) {
		auto mod = node->base.text;
		MAKAILIB_DEBUGLN_FULL("~~~~~~~~~~~~~ Transfer Mode: [", mod, "]");
		if (mod == "copy") {
			if (!(val.type->flags.isBasic or val.type->flags.isCopyable))
				context.error("Value is not of a copyable type!", node);
			mod = "val";
		}
		MAKAILIB_DEBUGLN_FULL("~~~~~~~~~~~~~ Transfer Mode: [", mod, "]");
		if (val.scope && val.scope->variable) {
			if (!val.scope->isPublic()) context.error("Token is not public!", node);
			if (val.scope->variable->isConstant && node->base.text != "copy")
				context.error("Constants can only be copied!", node);
			val.scope->variable->setFillState(node->base.text != "move");
		}
		return {{mod + " " + *val.source}, val.scope, val.type, val.direct, val.likelihood, val.parent, val.mayBeEmpty};
	}
	if (val.shouldBePushed()) {
		if (
			node->base.type == LTS_TT_INCREMENT
		||	node->base.type == LTS_TT_DECREMENT
		) context.top()->impl->writeMainLine("push ref", *val.source);
		else context.top()->impl->writeMainLine("push", *val.source);
	} else if (val.isStackTop() && val.isCopied()) {
		context.top()->impl->writeMainLine("copy", *val.source, "-> top");
	}
	if (
		node->base.text == "sizeof"
	||	node->base.text == "countof"
	||	node->base.text == "typeof"
	) {
		context.top()->impl->writeMainLine(node->base.text.sliced(0, -3));
		auto const retType = node->base.text == "typeof" ? context.basicType("type") : context.basicType("uint64");
		return {{"move top"}, retType->scope.asStrong(), retType, 1};
	}
	if (val.type->basic) {
		context.top()->impl->writeMainLine("op", bopName(context, node));
		return {{"move top"}, val.type->scope.asStrong(), val.type, val.direct.undefined(), val.likelihood + likelihoodOf(node)};
	} else return prefixResolve(context, node, val.type);
}

static Makai::String asFastOpQualifier(Core::BasicType const& type, ATransformer::Result const& rhs = {}) {
	Makai::Function<Makai::String(Makai::String const&)> qualifier =
		[] (Makai::String const& in) {
			return "<" + in + ">";
		}
	;
	if (!(rhs.direct.isUndefined() or rhs.direct.isString()))
		qualifier =
			[vx = rhs.direct.toString()] (Makai::String const& in) {
				return "<" + in + ":" + vx + ">";
			}
		;
	switch (type) {
		case Core::BasicType::AV2_BT_INT8:		return qualifier("i8");
		case Core::BasicType::AV2_BT_INT16:		return qualifier("i16");
		case Core::BasicType::AV2_BT_INT32:		return qualifier("i32");
		case Core::BasicType::AV2_BT_INT64:		return qualifier("i64");
		case Core::BasicType::AV2_BT_UINT8:		return qualifier("u8");
		case Core::BasicType::AV2_BT_UINT16:	return qualifier("u16");
		case Core::BasicType::AV2_BT_UINT32:	return qualifier("u32");
		case Core::BasicType::AV2_BT_UINT64:	return qualifier("u64");
		case Core::BasicType::AV2_BT_REAL32:	return qualifier("f32");
		case Core::BasicType::AV2_BT_REAL64:	return qualifier("f64");
		case Core::BasicType::AV2_BT_REAL128:	return qualifier("f128");
		case Core::BasicType::AV2_BT_VECTOR:	return qualifier("vec");
		case Core::BasicType::AV2_BT_MATRIX:	return qualifier("mat");
		case Core::BasicType::AV2_BT_BOOL:		return qualifier("bool");
		case Core::BasicType::AV2_BT_CHAR:		return qualifier("char");
	//	case Core::BasicType::AV2_BT_STRING:	return qualifier("str");
		default: return "";
	}
}

ATransformer::Result PostfixExpression::transform(Context& context, Node::Instance const& node) {
	if (node->base.type == LTS_TT_ELLIPSIS)
		return context.transform<Spread>(node);
	Expression expr;
	auto const val = expr.transform(context, node->leftSide);
	if (val.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->leftSide);
	if (!val.source)
		context.error("Invalid expression (Does not result in a value)!", node->leftSide);
	if (val.isCompilable() && node->base.text != "typeof") {
		auto const result = uopDirectResolve(val.direct, node->base);
		MAKAILIB_DEBUGLN_FULL("Operation (UOP) :: ", val.direct.toString(), " ", node->base.text, " = ", result.toString());
		if (!result.isUndefined())
			return {{result.toString() + " " + directName(context, result.type())->basicNumberName()}, val.type->scope.asStrong(), directName(context, result.type()), result, val.likelihood};
	}
	if (val.shouldBePushed()) {
		if (
			node->base.type == LTS_TT_INCREMENT
		||	node->base.type == LTS_TT_DECREMENT
		) context.top()->impl->writeMainLine("push ref", *val.source);
		else context.top()->impl->writeMainLine("push", *val.source);
	} else if (val.isStackTop() && val.isCopied()) {
		context.top()->impl->writeMainLine("copy", *val.source, "-> top");
	}
	context.top()->impl->writeMainLine("push val top");
	context.top()->impl->writeMainLine("swap");
	if (val.type->basic) {
		context.top()->impl->writeMainLine("op", uopName(context, node) + asFastOpQualifier(*val.type->basic));
		context.top()->impl->writeMainLine("pop");
		return {{"move top"}, val.type->scope.asStrong(), val.type, val.direct.undefined(), val.likelihood};
	} else {
		auto const result = postfixResolve(context, node, val.type);
		context.top()->impl->writeMainLine("pop");
		return result;
	}
}

static bool isLogicOp(Node::Instance const& node) {
	return (
		node->base.type == LTS_TT_LOGIC_OR
	or	node->base.type == LTS_TT_LOGIC_AND
	);
}

static bool isComparison(Node::Instance const& node) {
	return (
		node->base.type == LTS_TT_LESS_THAN
	or	node->base.type == LTS_TT_GREATER_THAN
	or	node->base.type == LTS_TT_COMPARE_GREATER_EQUALS
	or	node->base.type == LTS_TT_COMPARE_LESS_EQUALS
	or	node->base.type == LTS_TT_COMPARE_EQUALS
	or	node->base.type == LTS_TT_COMPARE_NOT_EQUALS
	or	node->base.type == LTS_TT_ORDER
	);
}

Makai::Data::Value directCast(Makai::Data::Value const& value, Core::BasicType const type) {
	switch (type) {
		default: return value;
		case Core::BasicType::AV2_BT_BOOL: return value.getBoolean();
		case Core::BasicType::AV2_BT_INT8:
		case Core::BasicType::AV2_BT_INT16:
		case Core::BasicType::AV2_BT_INT32:
		case Core::BasicType::AV2_BT_INT64: return value.getSigned();
		case Core::BasicType::AV2_BT_UINT8:
		case Core::BasicType::AV2_BT_UINT16:
		case Core::BasicType::AV2_BT_UINT32:
		case Core::BasicType::AV2_BT_UINT64: return value.getUnsigned();
		case Core::BasicType::AV2_BT_REAL32:
		case Core::BasicType::AV2_BT_REAL64:
		case Core::BasicType::AV2_BT_REAL128: return value.getReal();
		case Core::BasicType::AV2_BT_STRING: return (value.isString() ? value.getString() : value.toString());
	}
	return value;
}

ATransformer::Result specialDirectResolve(
	ATransformer::Context& context,
	ATransformer::Result value,
	Namespace::TypeRef type,
	Makai::UTF8String const& kw,
	Node::Instance const& node
) {
	ATransformer::Result out;
	if (kw == "as") {
		if (TypeDecl::stronger(value.type, type)) {
			Makai::Data::Value val;
			if (type->basic)
				val = directCast(value.direct, *type->basic);
			else val = value.direct;
			return {value.source, value.scope, type, value.direct, value.likelihood};
		}
		else context.error("Value cannot be converted to the given type!", node);
	} else if (kw == "is") {
		auto const match = value.type == type;
		return {{Makai::toString(match)}, context.basicType("bool")->scope.asStrong(), context.basicType("bool"), match};
	} else context.error("Unsupported direct operation!", node);
	return out;
}

ATransformer::Result Cast::transform(Context& context, Node::Instance const& node) {
	Expression expr;
	auto const lhs = expr.transform(context, node->leftSide);
	if (lhs.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->leftSide);
	if (!lhs.source)
		context.error("Invalid expression (Does not result in a value)!", node->leftSide);
	if (lhs.shouldBePushed() && !lhs.isCompilable())
		context.impl()->writeMainLine("push", *lhs.source);
	else if (lhs.isStackTop() && lhs.isCopied())
		context.impl()->writeMainLine("copy", *lhs.source, "-> top");
	auto const t = context.getType(node->rightSide);
	if (lhs.isCompilable())
		return specialDirectResolve(context, lhs, t.type, node->base.text, node->leftSide);
	auto const retType = t.type;
	if (node->content != Node::Content::AV2_TANC_UNSAFE_CAST && t.type->basic != Core::BasicType::AV2_BT_ANY && !TypeDecl::stronger(t.type, retType))
		context.error("Type of value cannot be converted to given type!", node);
	context.top()->impl->writeMainLine("as", t.type->name);
	return {{"move top"}, retType->scope.asStrong(), retType};
}

ATransformer::Result InfixExpression::transform(Context& context, Node::Instance const& node) {
	auto const sseAnd = "__sce_and_" + node->name();
	auto const sseOr = "__sce_or_" + node->name();
	Expression expr;
	bool lhsHasBeenPushed = false;
	auto const lhs = expr.transform(context, node->leftSide);
	if (lhs.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->leftSide);
	bool const comparison = isComparison(node);
	if (!lhs.source)
		context.error("Invalid expression (Does not result in a value)!", node->leftSide);
	if (lhs.isCompilable() && isLogicOp(node)) {
		if (lhs.direct.isFalsy() && node->base.type == LTS_TT_LOGIC_AND) return lhs;
		if (lhs.direct.isTruthy() && node->base.type == LTS_TT_LOGIC_OR) return lhs;
	}
	if (lhs.shouldBePushed() && !lhs.isCompilable()) {
		lhsHasBeenPushed = true;
		context.impl()->writeMainLine("push", *lhs.source);
	} else if (lhs.isStackTop() && lhs.isCopied()) {
		lhsHasBeenPushed = true;
		context.impl()->writeMainLine("copy", *lhs.source, "-> top");
	} else if (lhs.isStackTop()) lhsHasBeenPushed = true;
	if (isLogicOp(node) && !lhs.isCompilable()) {
		if (node->base.type == LTS_TT_LOGIC_AND) {
			context.impl()->writeMainLine("push val top");
			context.impl()->writeMainLine("jump if false", sseAnd);
		} if (node->base.type == LTS_TT_LOGIC_OR) {
			context.impl()->writeMainLine("push val top");
			context.impl()->writeMainLine("jump if true", sseOr);
		}
	}
	if (
		node->base.text == "as"
	||	node->base.text == "is"
	) {
		auto const t = context.getType(node->rightSide);
		if (lhs.isCompilable())
			return specialDirectResolve(context, lhs, t.type, node->base.text, node->leftSide);
		if (node->base.text == "is") {
			auto const retType = context.basicType("bool");
			context.top()->impl->writeMainLine(node->base.text, t.type->name);
			return {{"move top"}, retType->scope.asStrong(), retType};
		}
		auto const retType = t.type;
		if (t.type->basic != Core::BasicType::AV2_BT_ANY && !TypeDecl::stronger(t.type, retType))
			context.error("Value's type cannot be converted to given type!", node);
		context.top()->impl->writeMainLine(node->base.text, t.type->name);
		return {{"move top"}, retType->scope.asStrong(), retType};
	}
	auto const rhs = expr.transform(context, node->rightSide);
	if (rhs.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->rightSide);
	if (lhs.isCompilable() && isLogicOp(node)) {
		if (lhs.direct.isTruthy() && node->base.type == LTS_TT_LOGIC_AND) return rhs;
		if (lhs.direct.isFalsy() && node->base.type == LTS_TT_LOGIC_OR) return rhs;
	}
	if (!rhs.source)
		context.error("Invalid expression (Does not result in a value)!", node->rightSide);
	auto const likelihood = lhs.likelihood + rhs.likelihood + likelihoodOf(node);
	MAKAILIB_DEBUGLN_FULL("Left-Type: ", lhs.type->name);
	MAKAILIB_DEBUGLN_FULL("Right-Type: ", rhs.type->name);
	MAKAILIB_DEBUGLN_FULL("Left-Type = ", lhs.direct.toString());
	MAKAILIB_DEBUGLN_FULL("Right-Type = ", rhs.direct.toString());
	if (lhs.isCompilable() && rhs.isCompilable()) {
		auto result = bopDirectResolve(lhs.direct, rhs.direct, node->base);
		MAKAILIB_DEBUGLN_FULL("Operation (BOP) :: ", lhs.direct.toString(), " ", node->base.text, " ", rhs.direct.toString(), " = ", result.toString());
		if (!result.isUndefined()) {
			result = directCast(result, *TypeDecl::stronger(lhs.type, rhs.type)->basic);
			return {
				{result.toString() + " " + directName(context, result.type())->basicNumberName()},
				directName(context, result.type())->scope.asStrong(),
				directName(context, result.type()),
				result,
				likelihood
			};
		}
	}
	if (!lhsHasBeenPushed)
		context.top()->impl->writeMainLine("push", *lhs.source);
	if (
		(lhs.type != rhs.type)
	or	!(rhs.isCompilable() and !rhs.direct.isString())
	) {
		if (rhs.shouldBePushed())
			context.top()->impl->writeMainLine("push", *rhs.source);
		else if (rhs.isStackTop() && rhs.isCopied()) {
			context.top()->impl->writeMainLine("copy", *rhs.source, "-> top");
		}
	}
	if (!lhsHasBeenPushed && !lhs.isStackTop() && rhs.isStackTop())
		context.top()->impl->writeMainLine("swap");
	MAKAILIB_DEBUGLN_FULL("LHS = [", lhs.source.value(), "]");
	MAKAILIB_DEBUGLN_FULL("RHS = [", rhs.source.value(), "]");
	MAKAILIB_DEBUGLN_FULL("LHS Type: ", lhs.type ? lhs.type->name : "NO_TYPE");
	MAKAILIB_DEBUGLN_FULL("RHS Type: ", rhs.type ? rhs.type->name : "NO_TYPE");
	if (isLogicOp(node)) {
		if (node->base.type == LTS_TT_LOGIC_AND)
			context.impl()->writeMainLine("@target", sseAnd);
		if (node->base.type == LTS_TT_LOGIC_OR)
			context.impl()->writeMainLine("@target", sseOr);
		auto const t = TypeDecl::stronger(lhs.type, rhs.type);
		if (!t) context.error("Type mismatch in infix expression!", node);
		return {{"move top"}, t->scope.asStrong(), t, lhs.direct.undefined(), likelihood};
	} else if (auto const t = TypeDecl::stronger(lhs.type, rhs.type)) {
		MAKAILIB_DEBUGLN_FULL("Stronger: ", t->name);
		if (t->flags.isBasic) {
			if (lhs.type->basic == rhs.type->basic)
				context.top()->impl->writeMainLine(comparison ? "cmp" : "op", bopName(context, node) + asFastOpQualifier(*t->basic, rhs));
			else
				context.top()->impl->writeMainLine(comparison ? "cmp" : "op", bopName(context, node));
			return {{"move top"}, t->scope.asStrong(), t, lhs.direct.undefined(), likelihood};
		} else if (t->flags.isEnum && comparison) {
			if (lhs.type->base->basic == rhs.type->base->basic)
				context.top()->impl->writeMainLine("cmp", bopName(context, node) + asFastOpQualifier(*t->base->basic, rhs));
			else
				context.top()->impl->writeMainLine("cmp", bopName(context, node));
			return {{"move top"}, t->scope.asStrong(), t, lhs.direct.undefined(), likelihood};
		} else return infixResolve(context, node, t);
	} else if (
		lhs.type->flags.isArray
	&&	node->base.type == LTS_TT_STREAM_INSERT
	) {
		Namespace::TypeRef t = lhs.type;
		if (auto const _ = TypeDecl::stronger(lhs.type->base, rhs.type))
			context.top()->impl->writeMainLine("op apush");
		else context.error("Array element type mismatch!", node);
		return {{"move top"}, t->scope ? t->scope.asStrong() : null, t, lhs.direct.undefined(), likelihood};
	}
	context.error("Type mismatch in infix expression!", node);
}

ATransformer::Result Direct::transform(Context& context, Node::Instance const& node) {
	if (!node || node->content != Node::Content::AV2_TANC_VALUE)
		context.error("Expected value here!", node);
	auto value = node->value.toString();
	ATransformer::Result out;
	Namespace::TypeRef type;
	type = context.basicTypeOf(node->value);
	if (node->value.isBoolean())
		out.likelihood	= 0;
	else if (node->value.isString()) {
		out.likelihood	= 1;
	} else if (node->value.isBytes()) {
		auto const bv = "bin \"" + Makai::Convert::toBase<Makai::Convert::Base::CB_BASE64>(node->value.getBytes()) + "\"";
		value = bv;
		out.likelihood	= 1;
	} else if (node->value.isUnsigned()) {
		out.likelihood	= 1;
		value += " u64";
	} else if (node->value.isSigned()) {
		out.likelihood	= 1;
		value += " i64";
	} else if (node->value.isReal()) {
		out.likelihood	= 1;
		value += " f64";
	} else if (node->value.isNull())
		return {.source = {"nil"}, .direct = null};
	else context.error("Invalid constant!", node);
	out.source		= value;
	out.scope		= type->scope.asStrong();
	out.type		= type;
	out.direct		= node->value;
	return out;
}

ATransformer::Result PathExpression::transform(Context& context, Node::Instance const& node) {
	UTF8StringList path;
	ATransformer::Result result;
	if (node->content == Node::Content::AV2_TANC_NAME) {
		auto const [path, ns] = resolve(context, node);
		if (!ns)
			context.error("Symbol does not exist!", node);
		if (!ns->isPublic()) context.error("Token is not public!", node);
		result.source = addToStack(context, ns.asStrong(), node);
		if (ns->variable) {
			result.type		= ns->variable->type.asStrong();
			result.scope	= ns->variable->scope.asStrong();
			if (ns->variable->isCompiled())
				result.direct = ns->variable->value;
		} else result.scope = ns;
		return result;
	} if (node->leftSide->content == Node::Content::AV2_TANC_FN_CALL) {
		auto const fcall = context.transform<Call>(node->leftSide);
		path = context.pathOf(node->value.getString()).reverse();
		result = fcall;
	} else if (node->leftSide->content == Node::Content::AV2_TANC_SUBSCRIPT) {
		auto const sub = context.transform<Subscript>(node->leftSide);
		path = context.pathOf(node->value.getString()).reverse();
		result = sub;
	}  else if (node->leftSide->content == Node::Content::AV2_TANC_PATH) {
		auto const nsx = context.transform<PathExpression>(node->leftSide);
		path = context.pathOf(node->value.getString()).reverse();
		result = nsx;
		if (nsx.shouldBePushed())
			context.top()->impl->writeMainLine("push", *nsx.source);
		else if (nsx.isStackTop() && nsx.isCopied())
			context.top()->impl->writeMainLine("copy", *nsx.source, "-> top");
		return resolveSubfield(context, node, result.scope, path.front());
	} else if (node->leftSide->content == Node::Content::AV2_TANC_FAILABLE_PATH) {
		auto const success =  "__success_" + node->name();
		auto const fail =  "__fail_" + node->name();
		auto const nsx = context.transform<PathExpression>(node->leftSide);
		path = context.pathOf(node->value.getString()).reverse();
		result = nsx;
		if (nsx.shouldBePushed())
			context.top()->impl->writeMainLine("push", *nsx.source);
		else if (nsx.isStackTop() && nsx.isCopied())
			context.top()->impl->writeMainLine("copy", *nsx.source, "-> top");
		context.top()->impl->writeMainLine("push val top");
		context.top()->impl->writeMainLine("jump if nil", fail);
		auto const ox = resolveSubfield(context, node, result.scope, path.front());
		context.top()->impl->writeMainLine("@target", fail);
		return ox;
	} else if (node->leftSide->content == Node::Content::AV2_TANC_NAME) {
		path = context.pathOf(node->leftSide);
		auto const ns = context.resolve(path);
		path = context.pathOf(node->value.getString()).reverse();
		if (!ns)
			context.error("Symbol does not exist!", node);
		return resolveSubfield(context, node, ns, path.front());
	}
	if (!(result.scope && result.scope->subspaces.contains(path.front())))
		context.error("Subpath type doesn't contain the given member!", node->leftSide);
	return resolveSubfield(context, node, result.scope, path.front());
}

ATransformer::Result Expression::transform(Context& context, Node::Instance const& node) {
	if (!node) return {};
	MAKAILIB_DEBUGLN_FULL("Expression Type: ", Node::asString(node->content));
	switch (node->content) {
		case Node::Content::AV2_TANC_EMPTY:					return {};
		case Node::Content::AV2_TANC_VALUE:					return context.transform<Direct>(node);
		case Node::Content::AV2_TANC_BLOCK:					return context.transform<Block>(node);
		case Node::Content::AV2_TANC_ASSIGNMENT:			return context.transform<Assignment>(node);
		case Node::Content::AV2_TANC_DECLARATION:			return context.transform<Declaration>(node);
		case Node::Content::AV2_TANC_FN_CALL:				return context.transform<Call>(node);
		case Node::Content::AV2_TANC_DEFINITION:			return context.transform<Definition>(node);
		case Node::Content::AV2_TANC_PREFIX_OP:				return context.transform<PrefixExpression>(node);
		case Node::Content::AV2_TANC_INFIX_OP:				return context.transform<InfixExpression>(node);
		case Node::Content::AV2_TANC_POSTFIX_OP:			return context.transform<PostfixExpression>(node);
		case Node::Content::AV2_TANC_BRANCH:				return context.transform<Branch>(node);
		case Node::Content::AV2_TANC_INLINE_IF_ELSE:		return context.transform<InlineIfElse>(node);
		case Node::Content::AV2_TANC_LOOP:					return context.transform<Loop>(node);
		case Node::Content::AV2_TANC_INLINE_MINIMA:			return context.transform<InlineAssembly>(node);
		case Node::Content::AV2_TANC_ATTRIBUTE:				return context.transform<AttributeExpression>(node);
		case Node::Content::AV2_TANC_DROP:					return context.transform<Drop>(node);
		case Node::Content::AV2_TANC_NEW:					return context.transform<Create>(node);
		case Node::Content::AV2_TANC_IMPORT:				return context.transform<Import>(node);
		case Node::Content::AV2_TANC_ALIAS:					return context.transform<Aliasing>(node);
		case Node::Content::AV2_TANC_UNSCOPING:				return context.transform<Using>(node);
		case Node::Content::AV2_TANC_SUBSCRIPT:				return context.transform<Subscript>(node);
		case Node::Content::AV2_TANC_TYPE_EXTENSION:		return context.transform<TypeExtension>(node);
		case Node::Content::AV2_TANC_EMPTY_DECAY:			return context.transform<NullDecay>(node);
		case Node::Content::AV2_TANC_EVAL_BLOCK:			return context.transform<Evaluation>(node);
		case Node::Content::AV2_TANC_SWITCH:				return context.transform<SwitchMatch>(node);
		case Node::Content::AV2_TANC_REIFICATION:			return context.transform<TypeReification>(node);
		case Node::Content::AV2_TANC_UNION_DECL:			return context.transform<UnionTypeDecl>(node);
		case Node::Content::AV2_TANC_CAST:
		case Node::Content::AV2_TANC_UNSAFE_CAST:			return context.transform<Cast>(node);
		case Node::Content::AV2_TANC_NAME:
		case Node::Content::AV2_TANC_PATH:
		case Node::Content::AV2_TANC_FAILABLE_PATH:			return context.transform<PathExpression>(node);
		case Node::Content::AV2_TANC_EXPANSION:				return context.transform<Spread>(node);
		case Node::Content::AV2_TANC_PROOF:					return context.transform<Proof>(node);
		case Node::Content::AV2_TANC_ASSERTION:				return context.transform<Assertion>(node);
		case Node::Content::AV2_TANC_PROMOTION:				return context.transform<Promotion>(node);
		case Node::Content::AV2_TANC_DEMOTION:				return context.transform<Demotion>(node);
		case Node::Content::AV2_TANC_FILE_MODULE_DECL:		return context.transform<FileModule>(node);
		case Node::Content::AV2_TANC_EXIT:					return context.transform<Exit>(node);
		case Node::Content::AV2_TANC_STRING_INTERPOLATION:	return context.transform<StringInterpolation>(node);
		case Node::Content::AV2_TANC_DEFER:					return context.transform<Defer>(node);
		default: context.error("Unsupported expression!", node);
	}
}

ATransformer::Result TypeRequest::transform(Context& context, Node::Instance const& node) {
	ATransformer::Result rest;
	Namespace::TypeRef t;
	switch (node->content) {
		using enum Node::Content;
		case (AV2_TANC_REIFICATION):	t = context.transform<TypeReification>(node).type;		break;
		case (AV2_TANC_SUBSCRIPT):		t = context.transform<TemplateReification>(node).type;	break;
		case (AV2_TANC_ARRAY):			t = context.transform<ArrayTypeDecl>(node).type;		break;
		case (AV2_TANC_NULLABLE_DECL):	t = context.transform<NullableTypeDecl>(node).type;		break;
		case (AV2_TANC_DECLARATION):	t = context.transform<StructureDecl>(node).type;		break;
		case (AV2_TANC_FN_PROTOTYPE):	t = context.transform<FunctionTypeDecl>(node).type;		break;
		case (AV2_TANC_BLOCK):			t = context.transform<TupleTypeDecl>(node).type;		break;
		case (AV2_TANC_UNION_DECL):		t = context.transform<UnionTypeDecl>(node).type;		break;
		default:						if (auto const nx = context.fetch(node)) t = nx->type;	break;
	}
	if (!t) context.error("Type does not exist!", node);
	++t->uses;
	return {.type = t};
}


ATransformer::Result TraitRequest::transform(Context& context, Node::Instance const& node) {
	ATransformer::Result rest;
	Namespace::Instance t;
	Namespace::TraitRef tx;
	if (t = context.fetch(node))
		tx = t->trait;
	if (!tx) context.error("Trait does not exist!", node);
	return {.scope = t};
}

static void resolveEmptyAttribute(
	ATransformer::Context& context,
	Node::Instance const& node,
	Makai::UTF8Dictionary<Metadata::Instance>& attribs,
	Namespace::Instance const& ns
) {
	auto const [path, scope] = ATransformer::resolve(context, node, true);
	if (!(scope && scope->attribute)) context.error("Attribute does not exist!", node);
	if (scope->attribute->useCount < scope->attribute->globalMax)
		++scope->attribute->useCount;
	else context.error("Attribute limit reached!", node);
	if (!Attribute::matchesTarget(*ns, scope->attribute->target))
		context.error("Invalid attribute for given expression!", node);
	if (attribs.contains(scope->attribute->name))
		context.error("Reapplication of previous attribute!", node);
	auto const attr = Metadata::Instance::create();
	attribs[scope->attribute->name] = attr;
	attr->attribute = scope->attribute;
	Makai::UTF8StringList missing;
	for (auto& [name, field]: attr->attribute->fields)
		if (field.defaultValue.isUndefined())
			missing.pushBack(name);
		else attr->value[name] = field.defaultValue;
	if (missing.size())
		context.error("Required attribute parameters [" + missing.join(",") + "] missing!", node);
	scope->attribute->transform(context, ns, attr->value, *attr->attribute);
}

static Makai::UTF8StringList resolveAttribute(
	ATransformer::Context& context,
	Node::Instance const& node,
	Namespace::Instance const& ns,
	Makai::UTF8Dictionary<Metadata::Instance>& attribs
) {
	Makai::UTF8StringList newAttrs;
	if (node->isPathOrName()) {
		resolveEmptyAttribute(context, node, attribs, ns);
	} else if (node->content == Node::Content::AV2_TANC_FN_CALL) {
		auto const [path, scope] = ATransformer::resolve(context, node->leftSide, true);
		if (!(scope && scope->attribute)) context.error("Attribute does not exist!", node->leftSide);
		if (scope->attribute->useCount < scope->attribute->globalMax)
			++scope->attribute->useCount;
		else context.error("Attribute limit reached!", node);
		if (!Attribute::matchesTarget(*ns, scope->attribute->target))
			context.error("Invalid attribute for given expression!", node);
		if (attribs.contains(scope->attribute->name))
			context.error("Reapplication of previous attribute!", node->leftSide);
		auto const attr = Metadata::Instance::create();
		attr->attribute = scope->attribute;
		for (auto const& at: node->children) {
			if (!at)
				context.error("Invalid attribute field!", at);
			if (at->content != Node::Content::AV2_TANC_ASSIGNMENT)
				context.error("Invalid attribute field specifier!", at);
			if (at->leftSide->content != Node::Content::AV2_TANC_NAME)
				context.error("Expected name here!", at->leftSide);
			auto const name = at->leftSide->value.getString();
			MAKAILIB_DEBUGLN_FULL("~~~~~~~~~~~~ Attribute Field: ", name);
			if (attr->value.contains(name))
				context.error("Redeclaration of previously-declared field!", at->leftSide);
			if (!attr->attribute->fields.contains(name))
				context.error("Field does not exist for given attribute!", at);
			{
				if (at->rightSide->isPathOrName() && attr->attribute->fields[name].path) {
					attr->value[name] = context.pathOf(at->rightSide).join("/").toString();
				} else if (attr->attribute->fields[name].path) {
					context.error("Expected path here!", at->rightSide);
				} else if (at->rightSide->content == Node::Content::AV2_TANC_VALUE) {
					attr->value[name] = at->rightSide->value;
				} else {
					auto const expr = context.getExpression(at->rightSide);
					if (!expr.isCompilable())
						context.error("Expected direct value here!", at->rightSide);
					attr->value[name] = expr.direct;
				}
			}
		}
		Makai::UTF8StringList missing;
		for (auto const& [name, desc]: attr->attribute->fields) {
			if (!attr->value.contains(name)) {
				if (desc.defaultValue.isUndefined())
					missing.pushBack(name);
				else attr->value[name] = desc.defaultValue;
			} else if (attr->value[name].type() != desc.type)
				context.error("Attribute field ["+name+"] type mismatch!", node);
		}
		if (missing.size())
			context.error("Required attributes [" + missing.join(",") + "] missing!", node);
		attribs[scope->attribute->name] = attr;
		attr->attribute->transform(context, ns, attr->value, *attr->attribute);
		newAttrs.pushBack(scope->attribute->name);
	} else if (node->content == Node::Content::AV2_TANC_ARRAY) {
		for (auto const& attrib: node->children) {
			auto const attrs = resolveAttribute(context, attrib, ns, attribs);
			newAttrs.appendBack(attrs);
		}
	}
	return newAttrs;
}

ATransformer::Result AttributeExpression::transform(Context& context, Node::Instance const& node) {
	MAKAILIB_DEBUGLN_FULL("<attrib-expr>");
	auto const expr = context.getExpression(node->rightSide);
	if (!expr.scope) context.error("Expected scope here!", node->rightSide);
	Makai::UTF8Dictionary<Metadata::Instance> attributes;
	MAKAILIB_DEBUGLN_FULL("Resolving attributes for expression '", expr.scope->name, "'...");
	resolveAttribute(context, node->leftSide, expr.scope, attributes);
	Makai::StringList repeat;
	if (!expr.scope->function) {
		for (auto const& attr: expr.scope->meta.keys())
			if (attributes.contains(attr))
				repeat.pushBack(attr);
		if (repeat.size())
			context.error("Reapplication of previous attributes [" + repeat.join(",") + "]!", node->rightSide);
	}
	if (attributes.contains("Attribute"))
		if (!expr.scope->type) context.error("Expected structure here!", node->rightSide);
	expr.scope->meta.append(attributes);
	MAKAILIB_DEBUGLN_FULL("</attrib-expr>");
	return expr;
}

static Makai::UTF8String overloadName(Makai::List<Namespace::VariableRef> const& args) {
	Makai::UTF8String name;
	for (auto const& arg: args)
		name += "_" + arg->type->name;
	return name;
}

struct FunctionArgument {
	Node::Instance decl;
	Node::Instance arg;
};

static Makai::Nullable<FunctionArgument> resolveFunctionArgument(Node::Instance const& root, Node::Instance const& node) {
	if (node->content == Node::Content::AV2_TANC_ATTRIBUTE)
		return resolveFunctionArgument(root, node->rightSide);
	else if (
		node->base.type == LTS_TT_COLON
	or	node->base.type == LTS_TT_DECLARE
	) return FunctionArgument{root, node};
	else return null;
}

ATransformer::Result FunctionDecl::transform(Context& context, Node::Instance const& node) {
	auto [path, scope] = resolve(context, node->leftSide);
	if (scope) {
		if (!scope->isPureNamespace() && !scope->function)
			context.error("Symbol is already defined as a different kind!", node);
		context.scopeStack.pushBack(scope);
	} else scope = context.declare(path);
	if (!scope->function) {
		scope->function = scope->function.create();
		scope->function->name = path.join("_");
		scope->function->pureName = path.back();
	}
	if (node->templateDecl) {
		auto& fn = *scope->function;
		fn.generic = true;
		fn.declaration = node;
		scope->declaration = node;
		scope->state = context.scopeStack;
		return {.scope = scope};
	}
	auto const proto = node->middle;
	auto const fn = scope->function;
	fn->current.clear();
	List<Node::Instance> required, optional;
	for (auto const& arg: proto->children) {
		auto const desc = resolveFunctionArgument(arg, arg);
		if (!desc)
			context.error("Expected variable declaration here!", arg);
		auto const [full, base] = desc.value();
		if (base->rightSide)
			optional.pushBack(full);
		else if (optional.empty())
			required.pushBack(full);
		else context.error("Optional arguments must occur AFTER required ones!", full);
	}
	Namespace::TypeRef retType;
	if (proto->leftSide) {
		auto const ret = context.getExpression(proto->leftSide);
		retType = ret.type;
		if (!retType && !ret.scope)
			context.error("Return type does not exist!", proto->leftSide);
		retType = ret.scope->type;
		if (!retType)
			context.error("Return type does not exist!", proto->leftSide);
	}
	auto const impl = context.declare(Makai::UTF8StringList::from("<impl>" + node->name()));
	Function::OverloadRef current = current.create(), prev, first = current;
	current->fullImpl = first->fullImpl = first.asWeak();
	fn->current.pushBack(current);
	current->scope = impl.asWeak();
	for (auto& arg: required) {
		auto const ax = context.getExpression(arg);
		current->arguments.pushBack(ax.scope->variable);
		ax.scope->variable->fill();
	}
	current->entry = "__"+ fn->name + overloadName(current->arguments) + node->name();
	impl->impl->writePreLine("@def", current->entry, ":");
	impl->impl->writePreLine("enter", required.size() + optional.size());
	MAKAILIB_DEBUGLN_FULL("Overload: ", current->entry);
	auto const [vx, isExact] = fn->overloadFromVariables(current->arguments);
	if (vx && vx->hasImplementation)
		context.error("An overload already exists for this function!", node);
	fn->overloads.pushBack(current);
	List<Implementation::Instance> ovImpl;
	ovImpl.pushBack(impl->impl);
	for (auto const [opt, i]: Range::expand(optional)) {
		auto const overload = context.declare(Makai::UTF8StringList::from("<impl>" + node->name()));
		if (prev)
			prev->scope = nullptr;
		prev = current;
		current = current.create();
		current->fullImpl = first->fullImpl;
		current->decl = node->rightSide;
		current->proto = node->middle;
		fn->current.pushBack(current);
		current->arguments = prev->arguments;
		overload->varc = current->arguments.size();
		current->scope = overload;
		auto const ox = context.getExpression(opt);
		current->arguments.pushBack(ox.scope->variable);
		auto const [fx, isExact] = fn->overloadFromVariables(current->arguments);
		if (fx && fx->hasImplementation)
			context.error("An overload already exists for this function!", node);
		current->entry = "__" + fn->name + overloadName(current->arguments) + node->name();
		MAKAILIB_DEBUGLN_FULL("Overload: ", current->entry);
		overload->impl->writePreLine(ox.scope->variable->initializer->impl->toString());
		context.top()->impl->writeMainLine("push", ox.source.value());
		overload->impl->writePreLine("@def", current->entry, ":");
		ox.scope->variable->initializer = nullptr;
		ox.scope->variable->fill();
		fn->overloads.pushBack(current);
		ovImpl.pushBack(overload->impl);
		current->hasImplementation = true;
	}
	auto const argc = required.size() + optional.size();
	if (node->rightSide) {
		current->decl = node->rightSide;
		current->proto = node->middle;
		if (ovImpl.size()) {
			current = current.create();
			current->scope = context.top().asWeak();
		}
		context.functionStack.pushBack(current);
		impl->impl->writePreLine("bind ref", argc, "[0 -> 0]");
		impl->impl->writePreLine("clear", argc);
		//impl->impl->writePreLine("@target", current->scope->entryLabel(), ":");
		auto const def = context.getExpression(node->rightSide);
		if (retType && def.type && retType != def.type)
			context.error("Expression return type does not match function return type!", node);
		else if (!retType) {
			if (!def.type)
				retType = context.basicType("void");
			else retType = def.type;
		}
		if (def.mayBeEmpty && !(retType->flags.isNullable or retType->flags.isEmpty))
			context.error("Non-nullable functions cannot have potentially-empty values!", node);
		if (def.shouldBePushed())
			context.top()->impl->writeMainLine("push", *def.source);
		else if (def.isStackTop() && def.isCopied())
			context.top()->impl->writeMainLine("copy", *def.source, "-> top");
		current->hasImplementation = true;
		if (ovImpl.empty())
			current->scope = context.top().asWeak();
		//impl->impl->writeMainLine("@target", current->scope->exitLabel(), ":");
		impl->impl->writeMainLine("ret");
		context.functionStack.popBack();
	} else {
		impl->impl->writePreLine("blit ref", argc, "[0 -> 0]");
		impl->impl->writeMainLine("call", current->entry);
		if (ovImpl.size() == 1)
			current->scope = nullptr;
		first->scope = nullptr;
	}
	if (!retType)
		context.error("Missing function return type!", node);
	//	retType = context.basicType("void");
	if (retType->flags.isNullable)
		impl->impl->writePostLine("push null");
	impl->impl->writePostLine("exit");
	impl->impl->writePostLine("ret");
	for (usize _ = 0; _ < optional.size() + 1; ++_)
		impl->impl->writePostLine("@def .");
	context.pop(1 + optional.size());
	for (auto& ov: fn->current)
		ov->result = retType;
	current->result = retType;
	while (ovImpl.size() > 1) {
		auto const top = ovImpl.popBack();
		ovImpl.back()->writeMainLine(top->compose()->toString());
	}
	context.registerFunction(scope);
	context.pop(path.size());
	return {.scope = scope};
}

ATransformer::Result Assignment::transform(Context& context, Node::Instance const& node) {
	auto const ndecl = "__exists_" + node->name();
	if (node->middle) {
		auto lhs = context.getExpression(node->leftSide);
		if (lhs.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->leftSide);
		if (!(lhs.source && (lhs.type->flags.isArray or lhs.type->basic == Core::BasicType::AV2_BT_VECTOR)))
			context.error("Expected indexable value here!", node->leftSide);
		if (lhs.shouldBePushed())
			context.top()->impl->writeMainLine("push", *lhs.source);
		else if (lhs.isStackTop() && lhs.isCopied()) {
			context.top()->impl->writeMainLine("copy", *lhs.source, "-> top");
		}
		auto i = context.getExpression(node->middle);
		if (i.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->middle);
		if (!(i.source && TypeDecl::stronger(i.type, context.basicType("uint64"))))
			context.error("Expected integer here!", node->middle);
		if (i.direct.isUndefined() && i.shouldBePushed())
			context.top()->impl->writeMainLine("push", *i.source);
		if (node->base.type == LTS_TT_NULL_ASSIGN) {
			context.top()->impl->writeMainLine("push stack[-1]");
			if (i.direct.isUndefined()) {
				if (lhs.type->basic == Core::BasicType::AV2_BT_VECTOR)
					context.top()->impl->writeMainLine("mod" + asFastOpQualifier(*i.type->basic, {.direct = 4}));
				context.top()->impl->writeMainLine("push stack[-1]");
				context.top()->impl->writeMainLine("dyn get");
			} else if (i.direct.isInteger()) {
				if (lhs.type->basic == Core::BasicType::AV2_BT_VECTOR && i.direct.getUnsigned() > 3)
					context.error("Index range must be between 0 and 3!", node->rightSide);
				context.top()->impl->writeMainLine("get [", i.direct.getUnsigned(), "]");
			}
			else context.error("Expected integer here!", node->middle);
			context.top()->impl->writeMainLine("jump if not empty", ndecl);
		}
		auto const rhs = context.getExpression(node->rightSide);
		if (rhs.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->rightSide);
		if (!rhs.source)
			context.error("Expected value here!", node->rightSide);
		if (auto const t = TypeDecl::stronger(lhs.type->base, rhs.type)) {
			if (t != lhs.type->base)
				context.error("Right-hand type is weaker than left-hand type!", node);
			if (rhs.shouldBePushed())
				context.top()->impl->writeMainLine("push", *rhs.source);
			else if (rhs.isStackTop() && rhs.isCopied()) {
				context.top()->impl->writeMainLine("copy", *rhs.source, "-> top");
			}
			if (i.direct.isUndefined()) {
				if (lhs.type->basic == Core::BasicType::AV2_BT_VECTOR)
					context.top()->impl->writeMainLine("mod" + asFastOpQualifier(*i.type->basic, {.direct = 4}));
				context.top()->impl->writeMainLine("dyn set");
			}
			else if (i.direct.isInteger()) {
				if (lhs.type->basic == Core::BasicType::AV2_BT_VECTOR && i.direct.getUnsigned() > 3)
					context.error("Index range must be between 0 and 3!", node->rightSide);
				context.top()->impl->writeMainLine("set [", i.direct.getUnsigned(), "]");
			}
			else context.error("Expected integer here!", node->middle);
			if (node->base.type == LTS_TT_NULL_ASSIGN)
				context.top()->impl->writeMainLine("@target", ndecl);
			return {{"move top"}, lhs.scope, t, rhs.direct, rhs.likelihood};
		} else context.error("Type mismatch in assignment expression!", node);
	}
	auto lhs = context.getExpression(node->leftSide);
	if (lhs.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->leftSide);
	if (lhs.scope && lhs.scope->property) {
		if (!lhs.scope->property->setter)
			context.error("Cannot set a read-only property!", node->leftSide);
		auto& prop = *lhs.scope->property;
		context.impl()->main.popBack();
		if (lhs.shouldBePushed())
			context.top()->impl->writeMainLine("push", *lhs.source);
		else if (lhs.isStackTop() && lhs.isCopied())
			context.top()->impl->writeMainLine("copy", *lhs.source, "-> top");
		auto const rhs = context.getExpression(node->rightSide);
		auto const [set, isExact] = prop.setter->overloadFromTypes({lhs.parent, rhs.type}, Function::FuzzySearch::AV2_TCF_FS_ALL_EXCEPT_FIRST);
		if (!set)
			context.error("No suitable setter for expression type", node->rightSide);
		if (rhs.shouldBePushed())
			context.top()->impl->writeMainLine("push", *rhs.source);
		else if (rhs.isStackTop() && rhs.isCopied())
			context.top()->impl->writeMainLine("copy", *rhs.source, "-> top");
		context.top()->impl->writeMainLine("call", set->entry);
	}
	if (lhs.isStackTop() && lhs.isCopied())
		context.top()->impl->writeMainLine("copy", *lhs.source, "-> top");
	auto const rhs = context.getExpression(node->rightSide);
	if (rhs.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->rightSide);
	if (lhs.parent) {
		context.top()->impl->main.popBack();
		if (lhs.isStackTop() && lhs.isCopied())
			context.top()->impl->main.popBack();
		if (lhs.shouldBePushed())
			context.top()->impl->writeMainLine("push", *lhs.source);
		if (node->base.type == LTS_TT_NULL_ASSIGN) {
			context.top()->impl->writeMainLine("push val top");
			context.top()->impl->writeMainLine("jump if not empty", ndecl);
		}
		if (rhs.shouldBePushed())
			context.top()->impl->writeMainLine("push", *rhs.source);
		else if (rhs.isStackTop() && rhs.isCopied())
			context.top()->impl->writeMainLine("copy", *rhs.source, "-> top");
		context.top()->impl->writeMainLine("set [", lhs.likelihood, "]");
		return {{"move top"}, lhs.scope, lhs.type, rhs.direct, rhs.likelihood};
	}
	if (lhs.isCompilable() && !lhs.scope) context.error("Cannot assign a value to a direct value!", node->leftSide);
	if (node->base.type == LTS_TT_NULL_ASSIGN) {
		if (lhs.shouldBePushed())
			context.top()->impl->writeMainLine("push", *lhs.source);
		else if (lhs.isStackTop() && lhs.isCopied()) {
			context.top()->impl->writeMainLine("copy", *lhs.source, "-> top");
		}
		context.top()->impl->writeMainLine("jump if not empty", ndecl);
	}
	if (rhs.direct.isNull() && !lhs.type->flags.isNullable)
		context.error("Expected non-null value here!", node->rightSide);
	if (rhs.type && rhs.type->flags.isNullable && !lhs.type->flags.isNullable)
		context.error("Nullable values cannot directly convert to non-nullable values!", node->rightSide);
	if (lhs.type->flags.isNullable) {
		if (lhs.scope && lhs.scope->variable)
			lhs.scope->variable->fill();
		if (lhs.type != rhs.type && lhs.type->base != rhs.type)
			context.error("Type mismatch in assignment expression!", node->rightSide);
		if (lhs.isStackTop() && rhs.isStackTop())
			lhs.source = UTF8String("move stack[-1]");
		if (*lhs.source != *rhs.source)
			context.top()->impl->writeMainLine("copy", *rhs.source, "->", *lhs.source);
		if (!rhs.shouldBePushed())
			context.top()->impl->writeMainLine("pop");
		if (node->base.type == LTS_TT_NULL_ASSIGN)
			context.top()->impl->writeMainLine("@target", ndecl);
		return {lhs.source, lhs.scope, rhs.type, rhs.direct, rhs.likelihood};
	}
	if (auto const t = TypeDecl::stronger(lhs.type, rhs.type)) {
		if (t != lhs.type)
			context.error("Right-hand type is weaker than left-hand type!", node);
		if (lhs.isStackTop() && rhs.isStackTop())
			lhs.source = UTF8String("move stack[-1]");
		if (*lhs.source != *rhs.source)
			context.top()->impl->writeMainLine("copy", *rhs.source, "->", *lhs.source);
		if (!rhs.shouldBePushed())
			context.top()->impl->writeMainLine("pop");
		if (node->base.type == LTS_TT_NULL_ASSIGN)
			context.top()->impl->writeMainLine("@target", ndecl);
		return {lhs.source, lhs.scope, t, rhs.direct, rhs.likelihood};
	} else context.error("Type mismatch in assignment expression!", node);
}

ATransformer::Result Import::transform(Context& context, Node::Instance const& node) {
	auto const path = context.pathOf(node->leftSide);
	auto const fpath = path.join("/").toString();
	MAKAILIB_DEBUG_FULL("Import Path: ");
	for (auto& p: path)
		MAKAILIB_DEBUG_FULL("/", p);
	MAKAILIB_DEBUGLN_FULL("");
	auto const subinter = importer(fpath);
	// This is for testing purposes (probably (I don't know if I'll replace it))
	if (!subinter.structure) return {};
	for (auto& [name, imp]: context.root->subspaces["0__@Tx0_IMPORTS"]->subspaces)
		if (imp == subinter.structure) return {.scope = subinter.structure};
	context.symbols.append(subinter.symbols);
	context.registerImport(subinter.structure);
	return {.scope = subinter.structure};
}

ATransformer::Result Spread::transform(Context& context, Node::Instance const& node) {
	auto result = context.getExpression(node->leftSide);
	result.spreaded = true;
	return result;
}

ATransformer::Result PropertyDecl::transform(Context& context, Node::Instance const& node) {
	auto path = context.pathOf(node->middle);
	auto scope = context.top()->resolve(path);
	if (scope && !scope->property)
		context.error("Redeclaration of previously-declared symbol!", node->middle);
	if (!scope) {
		scope = context.declare(path);
		scope->property = scope->property.create();
	} else {
		context.scopeStack.pushBack(scope);
		path = decltype(path)::from(path.back());
	}
	auto& property = *scope->property;
	if (node->leftSide)
		property.getter = context.transform<PropertyGetter>(node->leftSide).scope->function;
	if (node->rightSide)
		property.setter = context.transform<PropertySetter>(node->leftSide).scope->function;
	context.pop(path.size());
	return {.scope = scope};
}

ATransformer::Result PropertyGetter::transform(Context& context, Node::Instance const& node) {
	auto const decl = context.transform<FunctionDecl>(node);
	if (decl.scope->function->current.size() != 1)
		context.error("Default arguments are not allowed in property declarations!", node);
	if (decl.scope->function->current.back()->arguments.size() != 1)
		context.error("Getters can only have exactly one argument!");
	return decl;
}

ATransformer::Result PropertySetter::transform(Context& context, Node::Instance const& node) {
	auto const decl = context.transform<FunctionDecl>(node);
	if (decl.scope->function->current.size() != 1)
		context.error("Default arguments are not allowed in property declarations!", node);
	if (decl.scope->function->current.back()->arguments.size() != 2)
		context.error("Getters can only have exactly two arguments!");
	return decl;
}

ATransformer::Result NamespaceDecl::transform(Context& context, Node::Instance const& node) {
	auto const path = context.pathOf(node->leftSide);
	if ((context.top()->resolve(path) && !context.top()->resolve(path)->isPureNamespace()))
		context.error("Redeclaration of previously-declared symbol!", node->leftSide);
	auto const scope = context.declare(path);
	scope->declaredAsNamespace = true;
	context.transform<Block>(node->rightSide);
	context.pop(path.size());
	return {.scope = scope, .mayBeEmpty = false};
}

ATransformer::Result KindDecl::transform(Context& context, Node::Instance const& node) {
	auto path = context.pathOf(node->leftSide);
	auto const parent = context.nearestVarScope();
	if (context.top()->resolve(path))
		context.error("Redeclaration of previously-declared symbol!", node->leftSide);
	auto const scope = context.declare(path);
	auto& var = *(scope->variable = scope->variable.create());
	var.name = scope->name;
	var.parentScope = parent.asWeak();
	var.id = parent->varc++;
	TypeRequest t;
	if (node->templateDecl) {
		var.declaration = node;
		scope->declaration = node;
		var.compile();
		var.type = context.basicType("bool").asWeak();
		return {.scope = scope, .type = var.type.asStrong()};
	} else context.error("Kind declarations must be templated!", node);
}

ATransformer::Result Declaration::transform(Context& context, Node::Instance const& node) {
	if (node->base.type == LTS_TT_NAMESPACE_RESOLVE)
		return context.transform<FunctionDecl>(node);
	if (node->base.type == LTS_TT_COLON || node->base.type == LTS_TT_DECLARE)
		return context.transform<VariableDecl>(node);
	if (node->base.type == LTS_TT_IDENTIFIER) {
		if (node->base.text == "struct")
			return context.transform<StructureDecl>(node);
		if (node->base.text == "prop")
			return context.transform<PropertyDecl>(node);
		if (node->base.text == "module")
			return context.transform<NamespaceDecl>(node);
		if (node->base.text == "enum")
			return context.transform<EnumDecl>(node);
		if (node->base.text == "kind")
			return context.transform<KindDecl>(node);
	}
	context.error("Invalid declaration!", node);
}

static Makai::Data::Value callDirect(ATransformer::Context& context, Function::Overload& ov, Makai::Data::Value::ArrayType const& args) {
	usize ivoc = 0;
	auto const tempScope = context.declare(Makai::UTF8StringList::from("<resolve>::" + ov.decl->name() + ov.entry + "__" + Makai::toString(ivoc)));
	for (auto const& [arg, index]: Makai::Range::expand(ov.proto->children)) {
		auto const ax = context.getExpression(arg);
		auto& av = *ax.scope->variable;
		av.fill();
		if (index < args.size())
			av.compile(args[index]);
		if (!av.isCompiled())
			context.error("Optional value does not resolve to a direct expression!", arg);
	}
	if (!ov.decl)
		context.error("Direct function does not contain a declaration!", ov.proto);
	auto const expr = context.getExpression(ov.decl);
	context.pop(1);
	if (expr.type && !expr.type->flags.isEmpty && expr.direct.isUndefined())
		context.error("This expression does not result in a direct value!", ov.decl);
	return expr.direct;
}

ATransformer::Result Call::transform(Context& context, Node::Instance const& node) {
	MAKAILIB_DEBUGLN_FULL("Handling call...");
	MAKAILIB_DEBUGLN_FULL("Left-side: ", node->leftSide->base.text);
	auto const dx = context.impl()->main.size();
	auto const fn = context.getExpression(node->leftSide);
	if (!fn.scope)
		context.error("Symbol does not exist!", node->leftSide);
	MAKAILIB_DEBUGLN_FULL(fn.scope->name);
	if (!fn.scope->function)
		context.error("Symbol is not a function!", node->leftSide);
	auto& f = *fn.scope->function;
	if (!fn.scope->isPublic())
		context.error("Cannot call this function in this scope (function is not public)!");
	Function::ArgTypes args;
	Makai::List<Result> argResults;
	usize const memspot = context.top()->impl->main.size();
	context.top()->impl->writeMainLine("");
	Makai::Data::Value::ArrayType directArgs;
	bool runtimeCall = false;
	for (auto const& arg: node->children) {
		auto const expr = context.getExpression(arg);
		if (expr.mayBeEmpty) context.error("One or more code paths may not result in a value!", arg);
		if (!expr.source)
			context.error("Expected value here!", arg);
		if (expr.shouldBePushed())
			context.top()->impl->writeMainLine("push", *expr.source);
		else if (expr.isStackTop() && expr.isCopied()) {
			context.top()->impl->writeMainLine("copy", *expr.source, "-> top");
		}
		args.pushBack(expr.type);
		argResults.pushBack(expr);
		if (expr.isCompilable())
			directArgs.pushBack(expr.direct);
		else runtimeCall = false;
	}
	MAKAILIB_DEBUGLN_FULL("Function: ", f.name);
	MAKAILIB_DEBUGLN_FULL("Overloads: [ ");
	for (auto const& ov: f.overloads)
		MAKAILIB_DEBUGLN_FULL("  ", ov->prototype(), ov->variadic ? "<variadic> " : " ");
	MAKAILIB_DEBUGLN_FULL("]");
	auto memArgs = args;
	if (fn.type)
		memArgs.reverse().pushBack(fn.type).reverse();
	auto const ovLookupSig = args.toList<UTF8String>([] (auto const& e) {return e->name;}).join(" ");
	auto const ovMemLookupSig = memArgs.toList<UTF8String>([] (auto const& e) {return e->name;}).join(" ");
	MAKAILIB_DEBUGLN_FULL("Looking for: [", ovLookupSig, "] or [", ovMemLookupSig, "]");
	if (!(
		f.overloadFromTypes(args, Function::FuzzySearch::AV2_TCF_FS_ALL_ARGS)
	or	f.overloadFromTypes(memArgs, Function::FuzzySearch::AV2_TCF_FS_ALL_EXCEPT_FIRST)
	)) context.error("No suitable overload exists!", node);
	auto [ovf, isExact] = f.overloadFromTypes(args, Function::FuzzySearch::AV2_TCF_FS_ALL_ARGS);
	bool isMemFn = false;
	if (!(ovf and isExact)) {
		auto const retry = f.overloadFromTypes(memArgs, Function::FuzzySearch::AV2_TCF_FS_ALL_EXCEPT_FIRST);
		if (!ovf && !(retry.match && !retry.match->staticEntity))
			context.error("No suitable overload exists!", node);
		if (retry && !ovf) {
			ovf = retry.match;
			isExact = retry.exact;
			isMemFn = true;
		}
	}
	auto& ov = *ovf;
	++ov.fullImpl->uses;
	if (isMemFn) {
		if (fn.isCompilable())
			directArgs.insert(fn.direct, 0);
		auto const pushAction = (fn.shouldBePushed()) ? Makai::toString("push ", *fn.source)  : "";
		auto const copyAction = (fn.isStackTop() && fn.isCopied()) ? Makai::toString("\ncopy ", *fn.source, " -> top")  : "";
		context.top()->impl->main[memspot] = pushAction + copyAction;
	}
	if (!runtimeCall && ov.variant.context >= ExecutionContext::AV2_TCB_EC_MIXED) {
		auto const ret = callDirect(context, ov, directArgs);
		context.impl()->main.eraseRange(-dx, -1);
		if (ret.isUndefined())
			return {.type = context.basicType("void")};
		else if (ret.isObject())
			return context.getExpression(context.evaluate(ret["eval"].getString()));
		else return {{ret.isNull() ? Makai::String("nil") : (ret.toString() + " " + directName(context, ret.type())->basicNumberName())}, nullptr, context.basicTypeOf(ret), ret};
	} else if (ov.variant.context < ExecutionContext::AV2_TCB_EC_COMPILE) {
		if (ov.variadic && !(args.back()->flags.isArray && argResults.back().spreaded)) {
			auto const vat = ov.arguments.back()->type;
			if (args.size() < ov.arguments.size()) {
				context.top()->impl->writeMainLine("new [",vat->name, ":0]");
			} else {
				context.top()->impl->writeMainLine("create [",vat->name, ":", (args.size() - ov.arguments.size()) + 1, "]");
			}
		} else if (!ov.variadic && argResults.size() && argResults.back().spreaded)
			context.top()->impl->writeMainLine("splat [", args.size(), "]");
		context.top()->impl->writeMainLine("call", ov.entry);
	}
	else context.error("It is forbidden to call a direct function with indirect arguments!", node);
	if (context.functionStack.size() && ov.variant.context == ExecutionContext::AV2_TCB_EC_RUNTIME) {
		auto& ctx = context.functionStack.back()->variant.context;
		if (ctx < ExecutionContext::AV2_TCB_EC_MIXED)
			context.functionStack.back()->variant.context = ExecutionContext::AV2_TCB_EC_RUNTIME;
		else context.error("Cannot call indirect functions inside mixed or direct functions!", node);
	}
	return {.source = {"move top"}, .scope = ov.result->scope.asStrong(), .type = ov.result, .mayBeEmpty = Makai::Cast::as<bool>(ov.result->flags.hasNoResult)};
}

ATransformer::Result Subscript::transform(Context& context, Node::Instance const& node) {
	auto const src = context.getExpression(node->leftSide);
	if (src.scope && src.scope->declaration)
		return context.transform<TemplateReification>(node);
	if (!src.source)
		context.error("Expected value here!", node->leftSide);
	if (!(src.type->flags.isArray || src.type->basic == Core::BasicType::AV2_BT_VECTOR))
		context.error("Value is not indexable!", node->leftSide);
	if (src.shouldBePushed())
		context.top()->impl->writeMainLine("push", *src.source);
	else if (src.isStackTop() && src.isCopied()) {
		context.top()->impl->writeMainLine("copy", *src.source, "-> top");
	}
	auto const index = context.getExpression(node->rightSide);
	if (index.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->rightSide);
	if (index.isCompilable()) {
		if (!index.direct.isInteger() or index.direct.getSigned() < 0)
			context.error("Direct value must be an unsigned integer here!", node->rightSide);
		if (src.type->basic == Core::BasicType::AV2_BT_VECTOR && index.direct.getUnsigned() > 3)
			context.error("Index range must be between 0 and 3!", node->rightSide);
		context.top()->impl->writeMainLine("at [", index.direct.getUnsigned(), "]");
	} else if (
		index.type == context.basicType("uint8")
	||	index.type == context.basicType("uint16")
	||	index.type == context.basicType("uint32")
	||	index.type == context.basicType("uint64")
	) {
		if (index.shouldBePushed())
			context.top()->impl->writeMainLine("push", *index.source);
		else if (index.isStackTop() && index.isCopied()) {
			context.top()->impl->writeMainLine("copy", *index.source, "-> top");
		}
		if (src.type->basic == Core::BasicType::AV2_BT_VECTOR)
			context.top()->impl->writeMainLine("mod" + asFastOpQualifier(*index.type->basic, {.direct = 4}));
		context.top()->impl->writeMainLine("dyn at");
	} else context.error("Expected unsigned integer here!", node->rightSide);
	auto const t = src.type->base;
	return {{"move top"}, t->scope.asStrong(), t};
}

ATransformer::Result Array::transform(Context& context, Node::Instance const& node) {
	Namespace::TypeRef prev;
	usize const count = node->children.size();
	for (auto const& arg: node->children) {
		auto const expr = context.getExpression(arg);
		if (expr.mayBeEmpty) context.error("One or more code paths may not result in a value!", arg);
		if (!expr.source)
			context.error("Expected value here!", arg);
		if (expr.shouldBePushed())
			context.top()->impl->writeMainLine("push", *expr.source);
		else if (expr.isStackTop() && expr.isCopied()) {
			context.top()->impl->writeMainLine("copy", *expr.source, "-> top");
		}
		if (!prev)
			prev = expr.type;
		else if (!(prev = TypeDecl::stronger(prev, expr.type)))
			context.error("Type mismatch here!", arg);
	}
	auto const arr = context.arrayFor(prev);
	if (count)
		context.top()->impl->writeMainLine(count ? "create" : "new", arr->name);
	return {{"move top"}, arr->scope.asStrong(), arr};
}

ATransformer::Result Create::transform(Context& context, Node::Instance const& node) {
	auto t = context.getType(node->leftSide).type;
	auto count = node->children.size();
	String opstr;
	if (t->flags.isArray) {
		opstr = "[" + t->name + ":" + Makai::toString(count) + "]";
	} else opstr = t->name;
	if (node->rightSide) {
		t = context.arrayFor(t);
		auto const sz = context.getExpression(node->rightSide);
		if (sz.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->rightSide);
		if (!sz.source)
			context.error("Expected value here!", node->rightSide);
		if (sz.direct.isInteger()) {
			if (sz.direct.isSigned() && sz.direct.getSigned() < 0)
				context.error("Arrays cannot have negative sizes!", node->rightSide);
			count = sz.direct.getUnsigned();
		} else if (!sz.direct.isUndefined() and !sz.direct.isInteger())
			context.error("Expected integer here!", node->rightSide);
		else if (!TypeDecl::stronger(sz.type, context.basicType("uint64")))
			context.error("Expected integer here!", node->rightSide);
		else if (sz.shouldBePushed())
			context.top()->impl->writeMainLine("push", *sz.source);
		else if (sz.isStackTop() && sz.isCopied())
			context.top()->impl->writeMainLine("copy", *sz.source, "-> top");
		if (!sz.direct.isUndefined())
			opstr = "[" + t->name + ":" + Makai::toString(count) + "]";
		else opstr = "*" + t->name;
	}
	if (node->children.size()) {
		context.top()->impl->writeMainLine("begin");
		auto const tempStart = context.top()->varc;
		context.top()->impl->writeMainLine("decl", count);
		context.top()->varc += count;
		if (t->flags.isStructure) {
			usize index = 0;
			Map<usize, UTF8String> remap;
			Map<UTF8String, bool> filled;
			for (auto& [name, entry]: t->fields) {
				MAKAILIB_DEBUGLN_FULL("Field: ", name, " -> ", entry->id);
				remap[entry->id] = name;
			}
			for (auto const& arg: node->children) {
				if (arg->content == Node::Content::AV2_TANC_ASSIGNMENT) {
					auto const field = context.pathOf(arg->leftSide);
					MAKAILIB_DEBUGLN_FULL("Setting Field: ", field.join("/"));
					if (field.size() > 1) context.error("Invalid field access!", arg->leftSide);
					if (!t->fields.contains(field.front()))
						context.error("Field does not exist!", arg->leftSide);
					if (filled.contains(field.front()))
						context.error("Field has already been set!", arg->leftSide);
					auto const expr = context.getExpression(arg->rightSide);
					if (expr.mayBeEmpty) context.error("One or more code paths may not result in a value!", arg);
					if (!expr.source)
						context.error("Expected value here!", arg->rightSide);
					auto const fx = t->fields[field.front()];
					if (TypeDecl::stronger(expr.type, fx->type.asStrong()) != fx->type)
						context.error("Type mismatch in field!", arg->rightSide);
					context.top()->impl->writeMainLine("copy", expr.source.value(), "-> local[", fx->id + tempStart, "]");
					if (!expr.shouldBePushed())
						context.top()->impl->writeMainLine("pop");
					filled[field.front()] = true;
				} else {
					if (filled.size() >= remap.size())
						context.error("All fields have been already set!", arg);
					while (filled.contains(remap[index]))
						++index;
					if (index >= t->fields.size())
						context.error("All fields have been already set!", arg);
					auto const expr = context.getExpression(arg);
					if (expr.mayBeEmpty) context.error("One or more code paths may not result in a value!", arg);
					if (!expr.source)
						context.error("Expected value here!", arg);
					auto const fx = t->fields[remap[index]];
					if (TypeDecl::stronger(expr.type, fx->type.asStrong()) != fx->type)
						context.error("Type mismatch in field!", arg);
					context.top()->impl->writeMainLine("copy", expr.source.value(), "-> local[", fx->id + tempStart, "]");
					if (!expr.shouldBePushed())
						context.top()->impl->writeMainLine("pop");
					filled[remap[index]] = true;
					++index;
				}
			}
		} else if (t->flags.isArray) {
			for (auto const& [arg, i]: Range::expand(node->children)) {
				auto const expr = context.getExpression(arg);
				if (TypeDecl::stronger(expr.type, t->base) != t->base)
					context.error("Type mismatch in array element!", arg);
				context.top()->impl->writeMainLine("copy", expr.source.value(), "-> local[", tempStart + i, "]");
				if (!expr.shouldBePushed())
					context.top()->impl->writeMainLine("pop");
			}
		} else if (t->flags.isBasic) {
			if (t->basic != Core::BasicType::AV2_BT_VECTOR && node->children.size() > 1)
				context.error("Scalar types can only take one value!", node->leftSide);
			if (t->basic == Core::BasicType::AV2_BT_VECTOR) {
				context.impl()->main.popBack();
				context.impl()->main.popBack();
				if (node->children.size() > 4)
					context.error("Vectors can only take at most four values!");
				context.top()->impl->writeMainLine("new", opstr);
				for (auto const& [arg, i]: Range::expand(node->children)) {
					auto const expr = context.getExpression(arg);
					if (!TypeDecl::stronger(expr.type, context.basicType("float32")))
						context.error("Expected float here!", node->rightSide);
					else if (expr.shouldBePushed())
						context.top()->impl->writeMainLine("push", *expr.source);
					else if (expr.isStackTop() && expr.isCopied())
						context.top()->impl->writeMainLine("copy", *expr.source, "-> top");
					context.top()->impl->writeMainLine("set [", *expr.source, "]");
				}
				return {{"move top"}, t->scope.asStrong(), t};
			}
		}
		context.top()->impl->writeMainLine("blit ref", count, "[", tempStart, "] -> global");
		context.top()->impl->writeMainLine("create", opstr);
		context.top()->impl->writeMainLine("end");
	} else context.top()->impl->writeMainLine("new", opstr);
	return {{"move top"}, t->scope.asStrong(), t};
}

ATransformer::Result Drop::transform(Context& context, Node::Instance const& node) {
	auto const at = context.transform<PathExpression>(node->leftSide);
	if (!at.source)
		context.error("Expression does not result in a value!", node->leftSide);
	if (!at.isCompilable())
		context.top()->impl->writeMainLine("drop", *at.source);
	return {};
}

ATransformer::Result InlineIfElse::transform(Context& context, Node::Instance const& node) {
	if (!node->rightSide)
		context.error("Missing [else] expression!");
	MAKAILIB_DEBUGLN_FULL("Handling inline if-else...");
	auto const iif = context.transform<Branch>(node);
	if (!(iif.source and iif.type)) context.error("inline if-elses must result in a value!", node);
	return iif;
}

ATransformer::Result Defer::transform(Context& context, Node::Instance const& node) {
	context.top()->deferred.pushBack(node->leftSide);
	if (context.loopStack.size() && context.top() != context.loopStack.back())
		context.loopStack.back()->deferred.pushBack(node->leftSide);
	if (context.functionStack.size() && context.top() != context.functionStack.back()->scope)
		context.functionStack.back()->scope->deferred.pushBack(node->leftSide);
	return {.scope = context.top()};
}

ATransformer::Result Branch::transform(Context& context, Node::Instance const& node) {
	static usize id = 0;
	if (node->base.text == "try") return context.transform<TryBlock>(node);
	auto const cond = context.getExpression(node->middle);
	auto const invert = (node->base.text == "unless" or node->base.text == "except");
	MAKAILIB_DEBUGLN_FULL("If-Condition: ", cond.type ? cond.type->name : "ERR", "(must be ", invert ? "TRUE" : "FALSE", ")");
	auto const varc = context.top()->varc;
	auto const ifScope = context.declare(UTF8StringList::from("<if>" + node->name() + "_" + Makai::toString(id++)));
	bool mayBeEmpty = false;
	ifScope->varc += varc;
	ifScope->implementContents = true;
	if (cond.isCompilable()) {
		context.pop(1);
		ATransformer::Result expr;
		if (cond.direct.isTruthy() != invert)
			expr = context.getExpression(node->leftSide);
		else if (node->rightSide)
			expr = context.getExpression(node->rightSide);
		return expr;
	} else {
		if (!cond.source)
			context.error("Expression does not result in a value!", node->middle);
		auto const ifTrueLabel = "__if_" + node->name() + "_true_";
		auto const ifFalseLabel = "__if_" + node->name() + "_false_";
		auto const ifEndLabel = "__if_" + node->name() + "_end_";
		if (cond.shouldBePushed())
			context.top()->impl->writeMainLine("push", cond.source.value());
		else if (cond.isStackTop() && cond.isCopied()) {
			context.top()->impl->writeMainLine("copy", *cond.source, "-> top");
		}
		ATransformer::Result ifTrue, ifFalse;
		auto const writeTrueBranch = [&] (bool const skipEndLabel = false) {
			auto const branchScope = context.declare(UTF8StringList::from("<if-true>" + node->name()));
			branchScope->varc += ifScope->varc;
			branchScope->implementContents = true;
			ifTrue = context.getExpression(node->leftSide);
			mayBeEmpty = mayBeEmpty or ifTrue.mayBeEmpty;
			if (ifTrue.source && ifTrue.shouldBePushed())
				branchScope->impl->writeMainLine("push", ifTrue.source.value());
			else if (ifTrue.isStackTop() && ifTrue.isCopied()) {
				branchScope->impl->writeMainLine("copy", *ifTrue.source, "-> top");
			}
			context.pop(1);
			ifScope->impl->writeMainLine("@target", ifTrueLabel, ":");
			ifScope->impl->writeMainLine(branchScope->compose()->toString());
			if (!skipEndLabel) ifScope->impl->writeMainLine("jump", ifEndLabel);
		};
		auto const writeFalseBranch = [&] (bool const skipEndLabel = false) {
			if (!node->rightSide) return;
			auto const branchScope = context.declare(UTF8StringList::from("<if-false>" + node->name()));
			branchScope->varc += ifScope->varc;
			branchScope->implementContents = true;
			ifFalse = context.getExpression(node->rightSide);
			mayBeEmpty = mayBeEmpty or ifFalse.mayBeEmpty;
			if (ifFalse.source && ifFalse.shouldBePushed())
				branchScope->impl->writeMainLine("push", ifFalse.source.value());
			else if (ifFalse.isStackTop() && ifFalse.isCopied()) {
				branchScope->impl->writeMainLine("copy", *ifFalse.source, "-> top");
			}
			context.pop(1);
			ifScope->impl->writeMainLine("@target", ifFalseLabel, ":");
			ifScope->impl->writeMainLine(branchScope->compose()->toString());
			if (!skipEndLabel) ifScope->impl->writeMainLine("jump", ifEndLabel);
		};
		if (cond.likelihood >= 0) {
			String const condType = (invert) ? "true" : "false";
			ifScope->impl->writeMainLine("jump if", condType, node->rightSide ? ifFalseLabel : ifEndLabel);
			writeTrueBranch();
			writeFalseBranch(true);
		} else {
			String const condType = (invert) ? "false" : "true";
			ifScope->impl->writeMainLine("jump if", condType, ifTrueLabel);
			writeFalseBranch();
			writeTrueBranch(true);
		}
		if (node->rightSide && ifTrue.type != ifFalse.type)
			context.error("Both paths return different types!", node);
		if (node->rightSide) {
			MAKAILIB_DEBUGLN_FULL("If-True-side: ", ifTrue.type ? ifTrue.type->name : "NO TYPE");
			MAKAILIB_DEBUGLN_FULL("If-False-side: ", ifFalse.type ? ifFalse.type->name : "NO TYPE");
		} else {
			MAKAILIB_DEBUGLN_FULL("If-True-side: ", ifTrue.type ? ifTrue.type->name : "NO TYPE");
			MAKAILIB_DEBUGLN_FULL("If-False-side: ", "NONE");
		}
		ifScope->impl->writePostLine("@target", ifEndLabel, ":");
		context.pop(1);
		context.impl()->writeMainLine(ifScope->compose()->toString());
		return {.source = {"move top"}, .type = ifTrue.type, .likelihood = ifTrue.likelihood + ifFalse.likelihood, .mayBeEmpty = mayBeEmpty or !node->rightSide};
	}
}

ATransformer::Result Loop::transform(Context& context, Node::Instance const& node) {
	auto const scope = UTF8StringList::from("__" + node->base.text + "_loop_" + node->name());
	ATransformer::Result exprOut;
	auto const varc = context.top()->varc;
	auto const loopScope = context.declare(scope);
	context.loopStack.pushBack(loopScope);
	loopScope->varc += varc;
	loopScope->implementContents = true;
	if (node->base.text == "do")			exprOut = context.transform<DoLoop>(node);
	else if (node->base.text == "while")	exprOut = context.transform<WhileLoop>(node);
	else if (node->base.text == "repeat")	exprOut = context.transform<RepeatLoop>(node);
	else if (node->base.text == "for")		exprOut = context.transform<ForLoop>(node);
	context.pop(scope.size());
	auto const lpi = loopScope->compose();
	MAKAILIB_DEBUGLN_FULL(loopScope->serialize().toFLOWString("  "));
	MAKAILIB_DEBUGLN_FULL(lpi->serialize().toFLOWString("  "));
	context.top()->impl->writeMainLine(lpi->toString());
	context.loopStack.popBack();
	return exprOut;
}

ATransformer::Result LoopBreak::transform(Context& context, Node::Instance const& node) {
	if (context.loopStack.empty())
		context.error("Not inside loop!", node);
	auto const loop = context.loopStack.back();
	auto const loopStart = loop->entryLabel();
	auto const loopEnd = loop->exitLabel();
	auto deferred = loop->deferred;
	while (deferred.size())
		context.getExpression(deferred.popBack());
	if (node->base.text == "break")
		context.top()->impl->writeMainLine("jump", loopEnd);
	else context.top()->impl->writeMainLine("jump", loopStart);
	return {.mayBeEmpty = node->base.text == "break"};
}

ATransformer::Result ForLoop::transform(Context& context, Node::Instance const& node) {
	auto const loopStart = context.top()->entryLabel();
	auto const loopEnd = context.top()->exitLabel();
	auto const loopScope = context.top();
	loopScope->impl->writePreLine("decl 2");
	Namespace::Instance varScope;
	if (node->leftSide->content == Node::Content::AV2_TANC_DECLARATION)
		varScope = context.transform<VariableDecl>(node->leftSide).scope;
	else {
		auto const vname = context.pathOf(node->leftSide);
		auto const scope = context.declare(vname);
		auto& var = *(scope->variable = scope->variable.create());
		var.name = scope->name;
		var.parentScope = loopScope.asWeak();
		var.id = loopScope->varc++;
		varScope = scope;
		context.pop(vname.size());
	}
	auto& elemVar = *varScope->variable;
	auto const toIterate = context.getExpression(node->middle);
	String const traversalVar = Makai::toString("local[", loopScope->varc++, "]");
	if (!toIterate.source)
		context.error("Expected value here!", node->middle);
	if (toIterate.mayBeEmpty)
		context.error("One or more code path does not result in a value!", node->middle);
	if (!toIterate.type->flags.isArray) {
		// TODO: iteratable objects (later)
		context.error("Only array for loops are currently supported!", node->middle);
	} else {
		if (!elemVar.type) elemVar.type = toIterate.type->base;
		else if (TypeDecl::stronger(elemVar.type.asStrong(), toIterate.type->base) != elemVar.type)
			context.error("Element type is stronger than variable type!", node->middle);
		if (toIterate.source && toIterate.shouldBePushed())
			loopScope->impl->writeMainLine("push", toIterate.source.value());
		else if (toIterate.isStackTop() && toIterate.isCopied())
			loopScope->impl->writeMainLine("copy", *toIterate.source, "-> top");
		context.top()->impl->writeMainLine("op inv");
		context.top()->impl->writeMainLine("copy move top ->", traversalVar);
		context.top()->impl->writeMainLine("pop");
		loopScope->impl->writeMainLine("push ref", traversalVar);
		loopScope->impl->writeMainLine("count");
		loopScope->impl->writeMainLine("@target", loopStart, ":");
		loopScope->impl->writeMainLine("push ref", traversalVar);
		loopScope->impl->writeMainLine("op apop");
		loopScope->impl->writeMainLine("copy move top ->", elemVar.getSource());
		loopScope->impl->writeMainLine("pop");
		elemVar.fill();
		auto const loopExpr = context.getExpression(node->rightSide);
		loopScope->impl->writeMainLine("push ref", traversalVar);
		loopScope->impl->writeMainLine("count");
		loopScope->impl->writeMainLine("jump if positive", loopStart);
		loopScope->impl->writeMainLine("@target", loopEnd, ":");
	}
	return {.scope = loopScope};
}

ATransformer::Result WhileLoop::transform(Context& context, Node::Instance const& node) {
	auto const loopStart = context.top()->entryLabel();
	auto const loopEnd = context.top()->exitLabel();
	auto const loopScope = context.top();
	loopScope->impl->writePreLine("@target", loopStart, ":");
	auto const condExpr = context.getExpression(node->leftSide);
	if (!condExpr.isCompilable()) {
		if (condExpr.shouldBePushed())
			loopScope->impl->writeMainLine("push", condExpr.source.value());
		else if (condExpr.isStackTop() && condExpr.isCopied()) {
			loopScope->impl->writeMainLine("copy", *condExpr.source, "-> top");
		}
		loopScope->impl->writeMainLine("jump if false", loopEnd);
	} else if (!condExpr.direct) return {};
	auto const loopExpr = context.getExpression(node->rightSide);
	loopScope->impl->writePostLine("jump", loopStart);
	loopScope->impl->writePostLine("@target", loopEnd, ":");
	return {.scope = loopScope};
}

ATransformer::Result RepeatLoop::transform(Context& context, Node::Instance const& node) {
	MAKAILIB_DEBUGLN_FULL("Iteration Count: ", node->leftSide->base.text);
	if (node->middle) {
		MAKAILIB_DEBUGLN_FULL("Iterand: ", node->middle->leftSide->base.text);
		MAKAILIB_DEBUGLN_FULL("Iterand Type: ", node->middle->rightSide->base.text);
	}
	auto const loopStart = context.top()->entryLabel();
	auto const loopEnd = context.top()->exitLabel();
	auto const loopScope = context.top();
	auto const vsn = UTF8StringList::from("##ITERATE::" + node->name());
	auto const varScope = context.declare(vsn);
	varScope->varc += loopScope->varc;
	auto& var = *(varScope->variable = varScope->variable.create());
	var.fill();
	var.id = loopScope->varc++;
	var.type = context.basicType("uint64").asWeak();
	var.name = "##ITERATE::" + node->name();
	context.pop(vsn.size());
	auto const it = context.getExpression(node->leftSide);
	String opq;
	if (it.isCompilable() or it.source) {
		if (!it.type)
			context.error("Expression must be an integer!", node->leftSide);
		if (auto const intType = TypeDecl::stronger(it.type, context.basicType("uint64"))) {
			if (intType->basic > Core::BasicType::AV2_BT_UINT64)
				context.error("Expression must be an integer!", node->leftSide);
			if (it.shouldBePushed())
				loopScope->impl->writePreLine("push", it.source.value());
			else if (it.isStackTop() && it.isCopied()) {
				loopScope->impl->writePreLine("copy", *it.source, "-> top");
			}
			opq = asFastOpQualifier(*intType->basic);
		} else context.error("Expression must be an integer!", node->leftSide);
	} else context.error("Expression must be an integer!", node->leftSide);
	if (it.isCompilable())
		var.compile(it.direct);
	else {
		loopScope->impl->writePreLine("push val", it.source.value());
		loopScope->impl->writePreLine("jump if false", loopEnd);
		loopScope->impl->writePreLine("copy", it.source.value(), "->", var.getSource());
		if (!it.shouldBePushed())
			context.top()->impl->writeMainLine("pop");
	}
	Namespace::VariableRef rv;
	if (node->middle) {
		auto const refVar = context.getExpression(node->middle);
		if (!(refVar.scope and refVar.scope->variable))
			context.error("Expected variable declaration here!", node->middle);
		(rv = refVar.scope->variable)->fill();
		if (it.isCompilable())
			rv->compile(it.direct);
		else loopScope->impl->writePreLine("copy ref", var.getSource(), "->", refVar.scope->variable->getSource());
		var.type = rv->type;
	}
	if (it.isCompilable()) {
		uint64 iv = it.direct.getUnsigned();
		ATransformer::Result lexpr;
		while (iv) {
			var.compile(iv);
			if (rv) rv->compile(iv);
			lexpr = context.getExpression(node->rightSide);
			--iv;
		}
		return {.scope = loopScope};
	} else {
		loopScope->impl->writePreLine("@target", loopStart, ":");
		auto const loopExpr = context.getExpression(node->rightSide);
		loopScope->impl->writePostLine("push ref", var.getSource());
		loopScope->impl->writePostLine("op dec", opq);
		loopScope->impl->writePostLine("jump if true", loopStart);
		loopScope->impl->writePostLine("@target", loopEnd, ":");
	}
	return {.scope = loopScope};
}

ATransformer::Result DoLoop::transform(Context& context, Node::Instance const& node) {
	auto const loopStart = context.top()->entryLabel();
	auto const loopEnd = context.top()->exitLabel();
	auto const loopScope = context.top();
	loopScope->impl->writePreLine("@target", loopStart, ":");
	auto const loopExpr = context.getExpression(node->rightSide);
	if (node->leftSide) {
		auto const condExpr = context.getExpression(node->leftSide);
		if (!condExpr.isCompilable()) {
			if (condExpr.shouldBePushed())
				loopScope->impl->writePostLine("push", condExpr.source.value());
			else if (condExpr.isStackTop() && condExpr.isCopied()) {
				loopScope->impl->writePostLine("copy", *condExpr.source, "-> top");
			}
			loopScope->impl->writePostLine("jump if true", loopStart);
		} else if (!condExpr.direct)
			return loopExpr;
	} else loopScope->impl->writePostLine("jump", loopStart);
	return {.scope = loopScope};
}

ATransformer::Result Definition::transform(Context& context, Node::Instance const& node) {
	if (node->base.text == "::")			return context.transform<FunctionDecl>(node);
	if (node->base.text == ":")				return context.transform<VariableDecl>(node);
	if (node->base.type == LTS_TT_DECLARE)	return context.transform<VariableDecl>(node);
	if (node->base.text == "prop")			return context.transform<PropertyDecl>(node);
	if (node->base.text == "struct")		return context.transform<StructureDecl>(node);
	if (node->base.text == "module")		return context.transform<NamespaceDecl>(node);
	if (node->base.text == "?")				return context.transform<NullableTypeDecl>(node);
	context.error("Unimplemented support for given declaration!", node);
}

ATransformer::Result InlineAssembly::transform(Context& context, Node::Instance const& node) {
	auto const scope = context.top()->impl;
	Makai::UTF8String interject = "";
	for (auto& tok: node->interject)
		interject += tok.text + " ";
	scope->writeMainLine(interject);
	return {};
}

ATransformer::Result TheEntireProgram::transform(Context& context, Node::Instance const& node) {
	ATransformer::Result result;
	for (auto const& child: node->children)
		result = context.getExpression(child);
	return result;
}

ATransformer::Result ArrayTypeDecl::transform(Context& context, Node::Instance const& node) {
	if (node->children.empty())
		context.error("Expected array type!", node);
	if (node->children.size() > 1)
		context.error("Arrays can only contain one type!", node);
	auto const t = context.arrayFor(context.getType(node->children.front()).type);
	context.registerType(t->scope.asStrong());
	return {.type = t};
}

ATransformer::Result NullableTypeDecl::transform(Context& context, Node::Instance const& node) {
	auto const t = context.nullableFor(context.getType(node).type);
	context.registerType(t->scope.asStrong());
	return {.type = t};
}

ATransformer::Result FunctionTypeDecl::transform(Context& context, Node::Instance const& node) {
	auto const scope = context.declare(UTF8StringList::from("<proto>" + node->name()));
	auto& type = *(scope->type = scope->type.create());
	type.flags.isFunction = true;
	type.base = context.getType(node->leftSide).type;
	for (auto& arg: node->children)
		type.args.pushBack(context.getType(arg).type);
	context.pop(1);
	context.registerType(scope);
	return {.type = scope->type};
}

ATransformer::Result TupleTypeDecl::transform(Context& context, Node::Instance const& node) {
	if (node->children.empty())
		context.error("Tuple must contain at least one type!", node);
	List<Namespace::TypeRef> types;
	for (auto const& [child, index]: Range::expand(node->children)) {
		auto const type = context.getType(child);
		if (!type.type)
			context.error("Expected type declaration here!");
		types.pushBack(type.type);
	}
	return {.type = context.tupleFor(types)};
}

ATransformer::Result UnionTypeDecl::transform(Context& context, Node::Instance const& node) {
	if (node->children.empty())
		context.error("Union type must contain at least one type!", node);
	List<Namespace::TypeRef> types;
	Map<Namespace::TypeRef, bool> visited;
	for (auto const& [child, index]: Range::expand(node->children)) {
		auto const type = context.getType(child);
		if (!type.type)
			context.error("Expected type declaration here!");
		if (visited.contains(type.type))
			context.error("Re-declaration of union type!", child);
		visited[type.type] = true;
		types.pushBack(type.type);
	}
	return {.type = context.unionFor(types)};
}

ATransformer::Result TypeExtension::transform(Context& context, Node::Instance const& node) {
	Namespace::TraitRef trait;
	if (node->templateDecl) {
		context.addGlobalTrait(
			SymbolTable::GlobalTrait{
				context.getTrait(node->middle),
				node->templateDecl,
				node->rightSide
			}
		);
		return {};
	}
	auto const type = context.getType(node->leftSide).type;
	context.scopeStack.pushBack(type->scope.asStrong());
	if (node->middle) {
		auto const trait = context.getTrait(node->middle);
		context.extendWithTrait(trait, type, node);
		type->traits[trait->name] = trait;
	}
	for (auto& extension: node->children) {
		auto const ext = context.getExpression(extension);
		if (!ext.scope)
			context.error("Invalid expression!", extension);
		auto const ns = ext.scope;
		if (ns->function) {
			for (auto& ov : ns->function->current)
			if (
				ov->variant == Function::Overload::Variant::Object::AV2_TCB_FO_VO_NONE
			or	ov->variant == Function::Overload::Variant::Object::AV2_TCB_FO_VO_CLASS
			) {
				if (ov->arguments.empty() or ov->arguments.front()->type != type.asWeak())
					context.error(
						"Missing valid [this] argument for member function!\n"
						"Did you make sure the type is correct, or to set function as [@Static]?"
						, extension
					);
				ov->variant = Function::Overload::Variant::Object::AV2_TCB_FO_VO_CLASS;
			}
		} else if (ns->property) {

		} else if (ns->type) {

		} else if (ns->isPureNamespace())
			context.error("This type of declaration is disallowed in this context!", extension);
		else context.error("Invalid/unsupported declaration!");
	}
	context.scopeStack.popBack();
	return {};
}

ATransformer::Result Await::transform(Context& context, Node::Instance const& node) {
	if (node->base.text != "await") return context.transform<AwaitBlock>(node);
	else return context.transform<AwaitOne>(node);
}

ATransformer::Result AwaitOne::transform(Context& context, Node::Instance const& node) {
	auto const scope = UTF8StringList::from("__await_" + node->name());
	auto const awaitScope = context.declare(scope);
	auto const awaitStart =  "__await_start_" + node->name();
	auto const awaitEnd = "__await_end_" + node->name();
	awaitScope->impl->writePreLine("@target", awaitStart, ":");
	auto expr = context.getExpression(node->leftSide);
	auto const awaitType = TypeDecl::stronger(expr.type, context.basicType("uint64"));
	if (expr.isCompilable())
		context.error("Cannot await on direct expressions!");
	if (expr.shouldBePushed())
		awaitScope->impl->writeMainLine("push", expr.source.value());
	else if (expr.isStackTop() && expr.isCopied())
		awaitScope->impl->writeMainLine("copy", *expr.source, "-> top");
	if (!expr.source)
		context.error("Await expressions can only be used in checkable values!");
	String check;
	if (expr.type->flags.isNullable)
		check = "exists";
	else if (expr.type->basic && expr.type->basic == Core::BasicType::AV2_BT_BOOL)
		check = "true";
	else context.error("Await expressions can only be used in checkable values!");
	awaitScope->impl->writeMainLine("jump if", check, awaitEnd);
	awaitScope->impl->writePostLine("yield");
	awaitScope->impl->writePostLine("jump", awaitStart);
	awaitScope->impl->writePostLine("@target", awaitEnd, ":");
	context.pop(scope.size());
	context.top()->impl->writeMainLine(awaitScope->compose()->toString());
	if (expr.type->flags.isNullable)
		expr.type = expr.type->base;
	return expr;
}

ATransformer::Result AwaitBlock::transform(Context& context, Node::Instance const& node) {
	auto const scope = UTF8StringList::from("__await_" + node->name());
	auto const awaitScope = context.declare(scope);
	auto const awaitStart =  "__await_start_" + node->name();
	auto const awaitEnd = "__await_end_" + node->name();
	auto const awaitNext = "__await_next_" + node->name();
	StringList awaitExprs;
	auto const awaitVarsStart = awaitScope->varc;
	awaitScope->varc += node->children.size();
	awaitScope->impl->writePreLine("decl", node->children.size());
	bool const awaitAny = node->base.text == "yield";
	for (auto const& [chk, index]: Range::expand(node->children)) {
		auto const expr = context.getExpression(node->leftSide);
		if (!expr.source)
			context.error("Await block expressions can only be used in checkable values!");
		if (expr.isCompilable())
			context.error("Cannot await on direct expressions!");
		awaitScope->impl->writeMainLine("copy", *expr.source, "-> local[", awaitVarsStart + index, "]");
		if (expr.type->flags.isNullable)
			awaitExprs.pushBack("exists");
		else context.error("Await block expressions can only be used in nullable values!");
	}
	awaitScope->impl->writePostLine("@target", awaitStart, ":");
	for (auto const& [expr, index]: Range::expand(awaitExprs)) {
		awaitScope->impl->writePostLine("push local[", awaitVarsStart + index, "]");
		if (awaitAny)
			awaitScope->impl->writePostLine("jump if", expr, awaitEnd);
		else awaitScope->impl->writePostLine("jump if not", expr, awaitNext);
	}
	awaitScope->impl->writePostLine("@target", awaitNext, ":");
	awaitScope->impl->writePostLine("yield");
	awaitScope->impl->writePostLine("jump", awaitStart);
	awaitScope->impl->writePostLine("@target", awaitEnd, ":");
	// TODO: Proper return type
	return {};
}

ATransformer::Result NullDecay::transform(Context& context, Node::Instance const& node) {
	auto const exit = "__null_decay_" + node->name() + "_end";
	ATransformer::Result result;
	auto const lhs = context.getExpression(node);
	if (lhs.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->leftSide);
	if (!(lhs.type && lhs.type->flags.isNullable))
		context.error("Expression must result in a nullable value!", node->leftSide);
	if (lhs.shouldBePushed())
		context.top()->impl->writeMainLine("push", lhs.source.value());
	else if (lhs.isStackTop() && lhs.isCopied())
		context.top()->impl->writeMainLine("copy", *lhs.source, "-> top");
	context.top()->impl->writeMainLine("push val top");
	context.top()->impl->writeMainLine("jump if not empty", exit);
	auto const rhs = context.getExpression(node);
	if (rhs.mayBeEmpty) context.error("One or more code paths may not result in a value!", node->rightSide);
	if (!(lhs.type->base != rhs.type))
		context.error("Type mismatch in null decay!", node->rightSide);
	if (rhs.shouldBePushed())
		context.top()->impl->writeMainLine("push", rhs.source.value());
	else if (rhs.isStackTop() && rhs.isCopied())
		context.top()->impl->writeMainLine("copy", *rhs.source, "-> top");
	context.top()->impl->writeMainLine("@target", exit);
	return {{"move top"}, null, lhs.type->base};
}

ATransformer::Result Evaluation::transform(Context& context, Node::Instance const& node) {
	ATransformer::Result result;
	if (context.top() == context.root)
		context.error("[eval] is not allowed in the global scope!", node);
	if (node->base.text == "for") {
		auto const expr = context.getExpression(node->middle);
		if (expr.type != context.metaInfoType())
			context.error("Value is not meta!", node->middle);
		String const id = expr.direct.getString();
		if (id.firstOf("ast/node@") == -1)
			context.error("Value is not of an expression!", node->middle);
		if (!context.symbols.expandAfter.contains(id))
			context.error("Somehow, this expression could not be found!", node->middle);
		auto const decl = context.evaluate(context.symbols.expandAfter[id]->interject);
		decltype(decl->children) children;
		if (decl->children.empty())
			children.pushBack(decl);
		else children.appendBack(decl->children);
		auto path = context.pathOf(node->leftSide);
		UTF8String vdecl = "@[Direct, Const] " + path.join() + " := <::>";
		auto& var = *context.getExpression(context.evaluate(vdecl)).scope->variable;
		for (auto& child: children) {
			auto const chid = ("ast/node@" + child->name()).toString();
			context.symbols.expandAfter[chid] = child;
			var.compile(chid);
			result = context.getExpression(context.evaluate(node->rightSide->interject));
		}
		return result;
	}
	if (node->value.isString())
		return context.getExpression(context.evaluate(node->value.getString()));
	auto const lhs = context.getExpression(node);
	if (lhs.type == context.metaInfoType()) {
		if (lhs.direct.isUndefined())
			context.error("Value is not meta!", node->leftSide);
		String const id = lhs.direct.getString();
		if (id.firstOf("ast/node@") == -1)
			context.error("Value is not of an expression!", node->leftSide);
		if (!context.symbols.expandAfter.contains(id))
			context.error("Somehow, this expression could not be found!", node->leftSide);
		return context.getExpression(context.evaluate(context.symbols.expandAfter[id]->interject));
	}
	if (lhs.isCompilable() && lhs.direct.isString())
		return context.getExpression(context.evaluate(lhs.direct.getString()));
	context.error("Invalid evaluation!", node->leftSide);
}

ATransformer::Result Proof::transform(Context& context, Node::Instance const& node) {
	bool success = false;
	auto const pscope = context.declare(UTF8StringList::from("<proof>::" + node->name()));
	pscope->declaredAsNamespace = false;
	for (auto const& child: node->children) {
		auto const chex = context.getExpression(child);
		if (!(chex.scope && chex.scope->variable))
			context.error("Expected variable declaration here!", child);
		if (chex.scope->variable->hasValue)
			context.error("Proof parameters may not have values!", child);
		chex.scope->variable->fill();
	}
	try {
		context.getExpression(node->leftSide);
		success = true;
	} catch (Makai::Error::Generic const& e) {
		success = false;
	}
	context.pop(1);
	return {.source = {Makai::toString(success)}, .type = context.basicType("bool"), .direct = success};
}

ATransformer::Result Assertion::transform(Context& context, Node::Instance const& node) {
	if (!node->leftSide) {
		auto const msg = context.getExpression(node->rightSide);
		if (!msg.direct.isString())
			context.error("Error message must be a direct string!");
		String const message = ": " + msg.direct.toString();
		context.error("Static Error: " + message, node->leftSide);
	}
	auto const expr = context.getExpression(node->leftSide);
	if (expr.direct.isUndefined())
		context.error("Expected direct expression here!", node->leftSide);
	else if (!expr.direct) {
		String message = "!";
		if (node->rightSide) {
			auto const msg = context.getExpression(node->rightSide);
			if (msg.direct.isString())
				context.error("Assertion message must be a direct string!");
			message = ": " + msg.direct.toString();
		}
		context.error("Assertion failed" + message, node->leftSide);
	}
	return {};
}

ATransformer::Result Promotion::transform(Context& context, Node::Instance const& node) {
	if (node->base.type == LTS_TT_DOT)
		return {.scope = context.metaInfoType()->scope.asStrong(), .type = context.metaInfoType()};
	auto const sym = context.getExpression(node->leftSide);
	auto result = context.info(sym.scope);
	return sym;
}

ATransformer::Result Demotion::transform(Context& context, Node::Instance const& node) {
	auto const expr = context.getExpression(node->leftSide);
	if (expr.direct.isUndefined())
		context.error("Value is not meta!", node->leftSide);
	if (expr.type == context.basicType("string"))
		return context.getExpression(context.evaluate(expr.direct.getString()));
	if (expr.type != context.metaInfoType())
		context.error("Value is not meta!", node->leftSide);
	String const id = expr.direct.getString();
	auto const mac = id.splitAtFirst('@');
	if (mac.front() == "type") {
		if (!context.symbols.types.contains(mac.back()))
			context.error("This type does not exist!", node->leftSide);
		return {.scope = context.symbols.all[mac.back()], .type = context.symbols.types[mac.back()]};
	}
	if (mac.front() == "ast/node") {
		if (!context.symbols.expandAfter.contains(mac.back()))
			context.error("Missing AST node!", node->leftSide);
		return context.getExpression(context.evaluate(context.symbols.expandAfter[id]->interject));
	}
	if (!context.symbols.all.contains(mac.back()))
		context.error("This symbol does not exist!", node->leftSide);
	return {.scope = context.symbols.all[mac.back()]};
}

ATransformer::Result Switch::transform(Context& context, Node::Instance const& node) {
	ATransformer::Result result;
	auto const varc = context.top()->varc;
	auto const switchScope = context.declare(UTF8StringList::from("<switch>" + node->name()));
	switchScope->varc += varc;
	switchScope->implementContents = true;
	auto const switchExpr = context.getExpression(node->leftSide);
	if (switchExpr.mayBeEmpty)
		context.error("One or more paths paths may not return a value!", node->leftSide);
	usize pickExprLoc = 0;
	if (!switchExpr.isCompilable()) {
		if (switchExpr.shouldBePushed())
			switchScope->impl->writeMainLine("push", switchExpr.source.value());
		else if (switchExpr.isStackTop() && switchExpr.isCopied())
			switchScope->impl->writeMainLine("copy", *switchExpr.source, "-> top");
		pickExprLoc = switchScope->impl->main.size();
		switchScope->impl->writeMainLine("");
	} else {
		if (!switchExpr.direct.isInteger())
			context.error("Expected enumerable value here!", node->leftSide);
		for (auto& caseExpr: node->children) {
			for (auto const& ccx: caseExpr->leftSide->children) {
				auto const match = context.getExpression(ccx);
				if (!match.isCompilable())
					context.error("Expected direct value here!", ccx);
				if (!match.direct.isInteger())
					context.error("Expected enumerable value here!", ccx);
				if (match.direct.getSigned() == switchExpr.direct.getSigned()) {
					context.pop(1);
					return context.getExpression(caseExpr->rightSide);
				}
			}
		}
		context.error("No matching case found!", node->leftSide);
	}
	if (!switchExpr.source)
		context.error("Expected value here!", node->leftSide);
	if (!(switchExpr.type->flags.isBasic or switchExpr.type->flags.isEnum))
		context.error("Expected enumeratable value here!", node->leftSide);
	auto switchType = switchExpr.type;
	if (!Core::isInteger(switchType->flags.isEnum ? *switchType->base->basic : *switchType->basic))
		context.error("Expected enumerable value here!", node->leftSide);
	auto const caseMarker = "__switch_case" + node->name();
	auto const switchEnd = "__switch_end" + node->name();
	auto const defaultCase = "__switch_default" + node->name();
	bool hasDefault = false;
	Makai::Map<ssize, String> matches;
	decltype(switchType) prevCaseType;
	bool isFirstCase = true;
	bool mayBeEmpty = false;
	if (node->children.size() < 2)
		context.error("Switch statements must have at least two cases!", node);
	MAKAILIB_DEBUGLN_FULL("Total cases: ", node->children.size());
	for (auto& caseExpr: node->children) {
		bool isDefaultCase = false;
		auto const caseScope = context.declare(UTF8StringList::from("<case>" + caseExpr->name()));
		caseScope->varc += switchScope->varc;
		caseScope->implementContents = true;
		if (!(
			caseExpr->leftSide->base.text == "else"
		or	caseExpr->leftSide->base.text == "_"
		)) {
			for (auto const& ccx: caseExpr->leftSide->children) {
				auto const match = context.getExpression(ccx);
				if (!match.isCompilable())
					context.error("Expected direct value here!", ccx);
				if (match.type != switchType)
					context.error("Type mismatch in switch case!", ccx);
				ssize matchIndex = match.direct.getSigned();
				if (matches.contains(matchIndex))
					context.error("A case for this value was already declared!", ccx);
				matches[matchIndex] = caseMarker + caseExpr->name();
			}
		} else if (!hasDefault) {
			hasDefault = true;
			isDefaultCase = true;
		} else context.error("Redeclaration of default case!", caseExpr->leftSide);
		auto const then = context.getExpression(caseExpr->rightSide);
		mayBeEmpty = mayBeEmpty or then.mayBeEmpty;
		if (!isFirstCase && prevCaseType != then.type)
			context.error("Case result mismatch!", caseExpr->rightSide);
		else if (isFirstCase)
			prevCaseType = then.type;
		result = then;
		if (then.shouldBePushed())
			caseScope->impl->writeMainLine("push", then.source.value());
		else if (then.isStackTop() && then.isCopied())
			caseScope->impl->writeMainLine("copy", *then.source, "-> top");
		context.pop(1);
		switchScope->impl->writeMainLine("@target", isDefaultCase ? defaultCase : (caseMarker + caseExpr->name()), ":");
		switchScope->impl->writeMainLine(caseScope->compose()->toString());
		switchScope->impl->writeMainLine("jump", switchEnd);
		isFirstCase = false;
	}
	auto const matchIndices = matches.keys();
	MAKAILIB_DEBUGLN_FULL("Total matches: ", matches.size());
	if (matchIndices.empty())
		context.error("Switch statement is empy!", node);
	auto const lowestIndex = matchIndices.front() < matchIndices.back() ? matchIndices.front() : matchIndices.back();
	auto const highestIndex = matchIndices.front() < matchIndices.back() ? matchIndices.back() : matchIndices.front();
	UTF8String choices = "[";
	auto const elseGoHere = (hasDefault ? defaultCase : switchEnd);
	for (ssize i = lowestIndex; i <= highestIndex; ++i)
		choices += " " + (matches.contains(i) ? matches[i] : elseGoHere);
	choices += " " + elseGoHere + " ]";
	switchScope->impl->main[pickExprLoc] = "pick " + choices;
	switchScope->impl->writePostLine("@target", switchEnd, ":");
	context.pop(1);
	context.impl()->writeMainLine(switchScope->compose()->toString());
	if (!result.source) return {};
	return {.source = {"move top"}, .type = result.type, .likelihood = result.likelihood + result.likelihood, .mayBeEmpty = mayBeEmpty or !hasDefault};
}

ATransformer::Result Match::transform(Context& context, Node::Instance const& node) {
	ATransformer::Result result;
	auto const varc = context.top()->varc;
	auto const matchScope = context.declare(UTF8StringList::from("<match>" + node->name()));
	matchScope->varc += varc;
	matchScope->implementContents = true;
	auto const caseMarker = "__match_case" + node->name();
	auto const caseSkipMarker = "__match_case_skip" + node->name();
	auto const matchEnd = "__match_end" + node->name();
	auto const defaultCase = "__match_default" + node->name();
	Node::Instance defaultCaseExpr;
	Namespace::TypeRef prevCaseType;
	bool isFirstCase = true;
	bool mayBeEmpty = false;
	MAKAILIB_DEBUGLN_FULL("Total cases: ", node->children.size());
	for (auto& caseExpr: node->children) {
		auto const caseScope = context.declare(UTF8StringList::from("<case>" + caseExpr->name()));
		caseScope->varc += matchScope->varc;
		caseScope->implementContents = true;
		if (!(
			caseExpr->leftSide->base.text == "else"
		or	caseExpr->leftSide->base.text == "_"
		)) {
			for (auto const& ccx: caseExpr->leftSide->children) {
				auto const match = context.getExpression(ccx);
				if (match.shouldBePushed())
					caseScope->impl->writeMainLine("push", match.source.value());
				else if (match.isStackTop() && match.isCopied())
					caseScope->impl->writeMainLine("copy", *match.source, "-> top");
				caseScope->impl->writeMainLine("jump if false", caseMarker + caseExpr->name());
			}
			caseScope->impl->writeMainLine("jump", caseSkipMarker + caseExpr->name());
		} else if (!defaultCaseExpr) {
			context.pop(1);
			defaultCaseExpr = caseExpr;
			continue;
		} else context.error("Redeclaration of default case!", caseExpr->leftSide);
		auto const then = context.getExpression(caseExpr->rightSide);
		mayBeEmpty = mayBeEmpty or then.mayBeEmpty;
		if (!isFirstCase && prevCaseType != then.type)
			context.error("Case result mismatch!", caseExpr->rightSide);
		else if (isFirstCase)
			prevCaseType = then.type;
		result = then;
		if (then.mayBeEmpty)
			context.error("One or more paths may not return a value!");
		if (then.shouldBePushed())
			caseScope->impl->writeMainLine("push", then.source.value());
		else if (then.isStackTop() && then.isCopied())
			caseScope->impl->writeMainLine("copy", *then.source, "-> top");
		context.pop(1);
		matchScope->impl->writeMainLine("@target", (caseMarker + caseExpr->name()), ":");
		matchScope->impl->writeMainLine(caseScope->compose()->toString());
		matchScope->impl->writeMainLine("jump", matchEnd);
		matchScope->impl->writeMainLine("@target", (caseSkipMarker + caseExpr->name()), ":");
		matchScope->impl->writeMainLine("end");
		isFirstCase = false;
	}
	if (defaultCaseExpr) {
		auto const caseScope = context.declare(UTF8StringList::from("<default>" + defaultCaseExpr->name()));
		caseScope->varc += matchScope->varc;
		caseScope->implementContents = true;
		auto const then = context.getExpression(defaultCaseExpr->rightSide);
		if (!isFirstCase && prevCaseType != then.type)
			context.error("Case result mismatch!", defaultCaseExpr->rightSide);
		else if (isFirstCase)
			prevCaseType = then.type;
		if (then.mayBeEmpty)
			context.error("One or more paths may not return a value!");
		if (then.shouldBePushed())
			caseScope->impl->writeMainLine("push", then.source.value());
		else if (then.isStackTop() && then.isCopied())
			caseScope->impl->writeMainLine("copy", *then.source, "-> top");
		context.pop(1);
		matchScope->impl->writeMainLine(caseScope->compose()->toString());
		result = then;
	}
	matchScope->impl->writePostLine("@target", matchEnd, ":");
	context.pop(1);
	context.impl()->writeMainLine(matchScope->compose()->toString());
	if (!result.source) return {};
	return {.source = {"move top"}, .type = result.type, .likelihood = result.likelihood + result.likelihood, .mayBeEmpty = mayBeEmpty or defaultCaseExpr};
}

static Makai::String matchType(decltype(LTS_TT_COMPARE_EQUALS) const type) {
	switch (type) {
		case LTS_TT_LESS_THAN:				return "negative";
		case LTS_TT_GREATER_THAN:			return "positive";
		case LTS_TT_COMPARE_GREATER_EQUALS:	return "not negative";
		case LTS_TT_COMPARE_LESS_EQUALS:	return "not positive";
		case LTS_TT_COMPARE_NOT_EQUALS:
		case LTS_TT_IDENTIFIER:
		case LTS_TT_LOGIC_AND:				return "nonzero";
		default: return "zero";
	}
}

ATransformer::Result ShortMatch::transform(Context& context, Node::Instance const& node) {
	ATransformer::Result result;
	auto const varc = context.top()->varc;
	auto const matchScope = context.declare(UTF8StringList::from("<short-match>" + node->name()));
	matchScope->varc += varc;
	matchScope->implementContents = true;
	auto const caseMarker = "__short_match_case" + node->name();
	auto const caseSkipMarker = "__short_match_case_skip" + node->name();
	auto const matchEnd = "__short_match_end" + node->name();
	auto const defaultCase = "__short_match_default" + node->name();
	Node::Instance defaultCaseExpr;
	Namespace::TypeRef prevCaseType;
	bool isFirstCase = true;
	bool mayBeEmpty = false;
	auto const matchVar = [&] {
		auto const vsn = UTF8StringList::from("##QUERY::" + node->name());
		auto const varScope = context.declare(vsn);
		varScope->varc += matchScope->varc;
		auto& var = *(varScope->variable = varScope->variable.create());
		var.fill();
		var.id = matchScope->varc++;
		var.name = "##QUERY::" + node->name();
		context.pop(vsn.size());
		auto const query = context.getExpression(node->middle);
		if (!query.source)
			context.error("Expected value here!", node->middle);
		matchScope->impl->writeMainLine("copy", *query.source, " ->", var.getSource());
		var.type = query.type.asWeak();
		if (!query.direct.isUndefined())
			var.compile(query.direct);
		return varScope->variable;
	} ();
	MAKAILIB_DEBUGLN_FULL("Total cases: ", node->children.size());
	for (auto& caseExpr: node->children) {
		auto const caseScope = context.declare(UTF8StringList::from("<case>" + caseExpr->name()));
		caseScope->varc += matchScope->varc;
		caseScope->implementContents = true;
		Makai::StandardOrder check = Makai::StandardOrder::EQUAL;
		bool invert = false;
		switch (caseExpr->base.type) {
			case (LTS_TT_COMPARE_GREATER_EQUALS):	invert = true;
			case (LTS_TT_LESS_THAN):				check = Makai::StandardOrder::LESS;
			break;
			case (LTS_TT_COMPARE_LESS_EQUALS):		invert = true;
			case (LTS_TT_GREATER_THAN):				check = Makai::StandardOrder::GREATER;
			break;
			case (LTS_TT_IDENTIFIER):
			case (LTS_TT_COMPARE_NOT_EQUALS):		invert = true;
			case (LTS_TT_COMPARE_EQUALS):			check = Makai::StandardOrder::EQUAL;
			break;
			default: context.error("Invalid case!", caseExpr);
		}
		if (!(
			caseExpr->leftSide->base.text == "else"
		or	caseExpr->leftSide->base.text == "_"
		)) {
			for (auto const& ccx: caseExpr->leftSide->children) {
				auto const match = context.getExpression(ccx);
				if (match.type != matchVar->type)
					context.error("Case type is not matched value type!", ccx);
				if (matchVar->isCompiled()) {
					context.pop(1);
					auto const ord = matchVar->value <=> match.direct;
					if (invert != (ord == check)) continue;
					return context.getExpression(caseExpr->rightSide);
				} else {
					if (match.shouldBePushed())
						caseScope->impl->writeMainLine("push", match.source.value());
					else if (match.isStackTop() && match.isCopied())
						caseScope->impl->writeMainLine("copy", *match.source, "-> top");
					caseScope->impl->writeMainLine("push val", matchVar->getSource());
					caseScope->impl->writeMainLine("cmp order");
					caseScope->impl->writeMainLine("jump if", matchType(caseExpr->base.type), caseMarker + caseExpr->name());
				}
			}
			if (!matchVar->isCompiled()) caseScope->impl->writeMainLine("jump", caseSkipMarker + caseExpr->name());
		} else if (!defaultCaseExpr) {
			context.pop(1);
			defaultCaseExpr = caseExpr;
			continue;
		} else context.error("Redeclaration of default case!", caseExpr->leftSide);
		if (matchVar->isCompiled()) {
			context.pop(1);
			continue;
		}
		auto const then = context.getExpression(caseExpr->rightSide);
		mayBeEmpty = mayBeEmpty or then.mayBeEmpty;
		if (!isFirstCase && prevCaseType != then.type)
			context.error("Case result mismatch!", caseExpr->rightSide);
		else if (isFirstCase)
			prevCaseType = then.type;
		result = then;
		if (then.mayBeEmpty)
			context.error("One or more paths may not return a value!");
		if (then.shouldBePushed())
			caseScope->impl->writeMainLine("push", then.source.value());
		else if (then.isStackTop() && then.isCopied())
			caseScope->impl->writeMainLine("copy", *then.source, "-> top");
		context.pop(1);
		matchScope->impl->writeMainLine("@target", (caseMarker + caseExpr->name()), ":");
		matchScope->impl->writeMainLine(caseScope->compose()->toString());
		matchScope->impl->writeMainLine("jump", matchEnd);
		matchScope->impl->writeMainLine("@target", (caseSkipMarker + caseExpr->name()), ":");
		matchScope->impl->writeMainLine("end");
		isFirstCase = false;
	}
	if (defaultCaseExpr) {
		if (matchVar->isCompiled()) return context.getExpression(defaultCaseExpr->rightSide);
		auto const caseScope = context.declare(UTF8StringList::from("<default>" + defaultCaseExpr->name()));
		caseScope->varc += matchScope->varc;
		caseScope->implementContents = true;
		auto const then = context.getExpression(defaultCaseExpr->rightSide);
		if (!isFirstCase && prevCaseType != then.type)
			context.error("Case result mismatch!", defaultCaseExpr->rightSide);
		else if (isFirstCase)
			prevCaseType = then.type;
		result = then;
		if (then.mayBeEmpty)
			context.error("One or more paths may not return a value!");
		if (then.shouldBePushed())
			caseScope->impl->writeMainLine("push", then.source.value());
		else if (then.isStackTop() && then.isCopied())
			caseScope->impl->writeMainLine("copy", *then.source, "-> top");
		context.pop(1);
		matchScope->impl->writeMainLine(caseScope->compose()->toString());
		result = then;
	}
	if (matchVar->isCompiled()) return {};
	matchScope->impl->writePostLine("@target", matchEnd, ":");
	context.pop(1);
	context.impl()->writeMainLine(matchScope->compose()->toString());
	if (!result.source) return {};
	return {.source = {"move top"}, .type = result.type, .likelihood = result.likelihood + result.likelihood, .mayBeEmpty = mayBeEmpty or defaultCaseExpr};
}

ATransformer::Result SwitchMatch::transform(Context& context, Node::Instance const& node) {
	if (node->leftSide)
		return context.transform<Switch>(node);
	else if (node->middle)
		return context.transform<ShortMatch>(node);
	else return context.transform<Match>(node);
}

ATransformer::Result TemplateReification::transform(Context& context, Node::Instance const& node) {
	auto const decl = context.fetch(node->leftSide);
	if (!decl)
		context.error("Symbol does not exist!", node->leftSide);
	if (!decl->declaration)
		context.error("Symbol is not a template!", node->leftSide);
	auto const curStack = context.scopeStack;
	context.scopeStack = decl->state;
	auto const reified = context.reify(decl->declaration, node->children);
	if (!reified)
		context.error("Reification Failure: " + reified.error(), node);
	context.scopeStack = curStack;
	return ATransformer::Result{.scope = reified.value(), .type = reified.value()->type};
}

ATransformer::Result TypeReification::transform(Context& context, Node::Instance const& node) {
	return context.getType(node->leftSide);
}

ATransformer::Result ExpandAfter::transform(Context& context, Node::Instance const& node) {
	context.symbols.expandAfter["ast/node@" + node->name()] = node;
	return {.type = context.metaInfoType(), .direct = ("ast/node@" + node->name()).toString()};
}

ATransformer::Result FileModule::transform(Context& context, Node::Instance const& node) {
	auto const path = context.pathOf(node->leftSide);
	if ((context.top()->resolve(path) && !context.top()->resolve(path)->isPureNamespace()))
		context.error("Redeclaration of previously-declared symbol!", node->leftSide);
	auto const scope = context.declare(path);
	scope->declaredAsNamespace = true;
	return {};
}

ATransformer::Result TryBlock::transform(Context& context, Node::Instance const& node) {
	auto const tryScope = context.declare(UTF8StringList::from("<try>::" + node->name()));
	tryScope->implementContents = true;
	auto& tryVar = *context.getExpression(node->middle).scope->variable;
	Namespace::TypeRef resultType;
	if (!tryVar.value.isUndefined()) {
		auto const expr = tryVar.value.isNull() ? context.getExpression(node->leftSide) : context.getExpression(node->rightSide);
		context.pop(1);
		return expr;
	}
	else if (!tryVar.type->flags.isNullable) {
		auto const expr = context.getExpression(node->leftSide);
		context.pop(1);
		context.impl()->writeMainLine(tryScope->compose()->toString());
		return expr;
	} else {
		ssize likelihood = 0;
		bool mayBeEmpty = false;
		tryVar.type = tryVar.type->base;
		auto const tryLabel = "__try_" + node->name();
		auto const elseLabel = "__try_else_" + node->name();
		auto const tryEndLabel = "__try_end_" + node->name();
		context.impl()->writeMainLine("push", tryVar.getSource());
		if (node->rightSide)
			context.impl()->writeMainLine("jump if null", elseLabel);
		else context.impl()->writeMainLine("jump if null", tryEndLabel);
		auto const scope = context.declare(UTF8StringList::from("<exists>::" + node->name()));
		scope->implementContents = true;
		auto const expr = context.getExpression(node->leftSide);
		resultType = expr.type;
		likelihood += expr.likelihood;
		mayBeEmpty = mayBeEmpty or expr.mayBeEmpty;
		context.pop(1);
		context.impl()->writeMainLine(scope->compose()->toString());
		if (node->rightSide) {
			context.impl()->writeMainLine("jump", tryEndLabel);
			context.impl()->writeMainLine("@target", elseLabel);
			auto const scope = context.declare(UTF8StringList::from("<else>::" + node->name()));
			scope->implementContents = true;
			auto const expr = context.getExpression(node->rightSide);
			likelihood += expr.likelihood;
			mayBeEmpty = mayBeEmpty or expr.mayBeEmpty;
			context.pop(1);
			context.impl()->writeMainLine(scope->compose()->toString());
			if (resultType != expr.type)
				context.error("[else] branch results in different value than [try] branch!", node);
		}
		context.impl()->writeMainLine("@target", tryEndLabel);
		context.pop(1);
		context.impl()->writeMainLine(tryScope->compose()->toString());
		return {.source = {"move top"}, .type = resultType, .likelihood = likelihood, .mayBeEmpty = mayBeEmpty or !node->rightSide};
	}
}

ATransformer::Result StringInterpolation::transform(Context& context, Node::Instance const& node) {
	StringList parts;
	if (node->value.isArray())
		parts = node->value.getArray().toList<String>([] (auto const& e) {return e.getString();});
	List<Result> stack;
	parts.reverse();
	UTF8String base;
	if (parts.size()) base = parts.popBack();
	usize const count = node->children.size();
	for (usize i = 0; i < count; ++i) {
		auto const expr = context.getExpression(node->children[i]);
		if (!expr.direct.isUndefined()) {
			if (expr.direct.contains("::type")) {
				// TODO: Direct structured data
			} else base += expr.direct.isString() ? expr.direct.getString() : expr.direct.toString();
			if (parts.size()) base += parts.popBack();
		} else {
			if (expr.mayBeEmpty)
				context.error("One or more paths may not return a value!");
			if (expr.shouldBePushed())
				context.impl()->writeMainLine("push", expr.source.value());
			else if (expr.isStackTop() && expr.isCopied())
				context.impl()->writeMainLine("copy", *expr.source, "-> top");
			if (expr.type != context.basicType("string")) {
				if (expr.type->flags.isBasic)
					context.impl()->writeMainLine("op strfy");
				else if (expr.type->methods.contains("toString")) {
					auto const ov = expr.type->methods["toString"]->overloadFromTypes({expr.type});
					if (!ov)
						context.error("Value is not implicitly convertible to string!", node->children[i]);
					context.impl()->writeMainLine("call", ov.match->entry);
				} else context.error("Value is not implicitly convertible to string!", node->children[i]);
			}
			if (base.size())
				context.impl()->writeMainLine("push", base);
			base.clear();
			if (parts.size()) {
				context.impl()->writeMainLine("swap");
				base += parts.popBack();
			}
		}
	}
	if (stack.size()) {
		if (base.size()) context.impl()->writeMainLine("push", base);
		if (stack.size() > 1)
			context.impl()->writeMainLine("op add [", stack.size() + !base.empty() - 1, "] <str>");
	}
	auto const strType = context.basicType("string");
	if (stack.empty()) return {.source = {base.toString()}, .scope = strType->scope.asStrong(), .type = strType, .direct = base.toString()};
	else return {.source = {"move top"}, .scope = strType->scope.asStrong(), .type = strType};
}


ATransformer::Result TypeCountSizeOf::transform(Context& context, Node::Instance const& node) {
	auto val = context.getExpression(node->leftSide);
	auto const nbt = node->base.text;
	if (!val.source)
		context.error("Invalid expression (Does not result in a value)!", node->leftSide);
	if (val.mayBeEmpty)
		context.error("One or more code paths may not result in a value!", node->leftSide);
	if (val.isCompilable()) {
		if (nbt == "typeof" && val.type != context.basicType("any")) {
			auto result = context.info(val.type->scope.asStrong());
			if (val.direct.contains("::origin"))
				result.type = context.symbols.types[val.direct["::origin"].getString()];
			result.source = result.type->metaID();
			return result;
		} else if (nbt == "countof" or nbt == "sizeof") {
			Nullable<u64> szx = null;
			auto type = val.type;
			if (val.direct.contains("::origin")) {
				type = context.symbols.types[val.direct["::origin"].getString()];
				szx = val.direct["::data"].size();
			}
			if (nbt == "sizeof") {
				if (!type->byteSize)
					context.error("Type's byte size cannot be deduced at compile-time!", node->leftSide);
				szx = type->byteSize;
			}
			else if (!szx) szx = val.direct.size();
			return {.source = {Makai::toString(*szx)}, .type = context.basicType("uint64"), .direct = *szx};
		}
	}
	if (val.shouldBePushed() && !val.isCompilable())
		context.impl()->writeMainLine("push", *val.source);
	else if (val.isStackTop() && val.isCopied())
		context.impl()->writeMainLine("copy", *val.source, "-> top");
	if (nbt == "typeof") {
		context.impl()->writeMainLine("type");
		return {.source = {"move top"}, .type = context.basicType("type")};
	} else {
		context.impl()->writeMainLine(nbt == "sizeof" ? "size" : "count");
		return {.source = {"move top"}, .type = context.basicType("uint64")};
	}
}

Namespace::TypeRef ATransformer::Context::basicType(UTF8String const& name) {
	auto const scope = resolve(UTF8StringList::from(name));
	if (!(scope && scope->type))
		error("Basic type ["+name+"] does not exist!\nDid you forget to [using import core.types]?");
	return scope->type;
}

Namespace::TypeRef ATransformer::Context::basicTypeOf(Makai::Data::Value const& value) {
	if (value.isBoolean()) {
		return basicType("bool");
	} else if (value.isString()) {
		return basicType("string");
	} else if (value.isUnsigned()) {
		return basicType("uint64");
	} else if (value.isSigned()) {
		return basicType("int64");
	} else if (value.isReal()) {
		return basicType("float64");
	} else return nullptr;
}

Namespace::TypeRef ATransformer::Context::arrayFor(Namespace::TypeRef const& type) {
	if (!type) return nullptr;
	if (!symbols.arrays.contains(type.asWeak())) {
		auto const arr = type.create();
		arr->flags.isValueType = type->flags.isValueType && !(type->flags.isArray or type->basic == Core::BasicType::AV2_BT_ANY);
		arr->flags.isArray = true;
		arr->base = type;
		arr->name = type->name + "Array";
		auto const nsp = Namespace::Instance::create(arr->name);
		arr->scope = nsp.asWeak();
		nsp->type = arr;
		registerType(nsp);
		auto& ns = *nsp;
		ns.type = arr;
		symbols.arrays[type.asWeak()] = arr;
		return arr;
	} else return symbols.arrays[type.asWeak()];
}

Namespace::TypeRef ATransformer::Context::nullableFor(Namespace::TypeRef const& type) {
	if (!type) return nullptr;
	if (!symbols.nullables.contains(type.asWeak())) {
		auto const arr = type.create();
		arr->flags.isNullable = true;
		arr->base = type;
		arr->name = type->name + "OrNull";
		auto const nsp = Namespace::Instance::create(arr->name);
		arr->scope = nsp.asWeak();
		nsp->type = arr;
		registerType(nsp);
		auto& ns = *nsp;
		ns.type = arr;
		symbols.nullables[type.asWeak()] = arr;
		return arr;
	} else return symbols.nullables[type.asWeak()];
}

Namespace::TypeRef ATransformer::Context::tupleFor(List<Namespace::TypeRef> const& types) {
	usize id = 0;
	if (types.size() == 1) return types.back();
	if (!symbols.tuples.contains(types)) {
		auto const scope = Namespace::Instance::create("<tuple>::" + Makai::toString(++id));
		scopeStack.pushBack(scope);
		auto const tup = Namespace::TypeRef::create();
		tup->scope = scope.asWeak();
		for (auto const& [type, index]: Range::expand(types)) {
			auto const vscope = declare(Makai::toString("_", index));
			tup->name += type->name;
			auto& varg = *(vscope->variable = vscope->variable.create());
			varg.type = type.asWeak();
			varg.name = vscope->name;
			varg.id = index;
			tup->fields[varg.name] = vscope->variable;
			varg.parentScope = scope.asWeak();
			varg.fieldOf = tup;
			pop(1);
		}
		tup->name += "_Tuple";
		scopeStack.popBack();
		scope->type = tup;
		registerType(scope);
		return tup;
	} else return symbols.tuples[types];
}

Namespace::TypeRef ATransformer::Context::unionFor(List<Namespace::TypeRef> const& types) {
	usize id = 0;
	if (types.size() == 1) return types.back();
	if (!symbols.unions.contains(types)) {
		auto const scope = Namespace::Instance::create("<union>::" + Makai::toString(++id));
		scopeStack.pushBack(scope);
		auto const tup = Namespace::TypeRef::create();
		tup->scope = scope.asWeak();
		for (auto const& [type, index]: Range::expand(types)) {
			auto const vscope = declare(type->scope->name);
			tup->name += type->name;
			auto& varg = *(vscope->variable = vscope->variable.create());
			varg.type = type.asWeak();
			varg.name = vscope->name;
			varg.id = 0;
			tup->fields[varg.name] = vscope->variable;
			varg.parentScope = scope.asWeak();
			varg.fieldOf = tup;
			pop(1);
		}
		auto const vscope = declare(Makai::toString("any"));
		auto& varg = *(vscope->variable = vscope->variable.create());
		varg.type = basicType("any").asWeak();
		varg.name = vscope->name;
		varg.id = 0;
		tup->fields[varg.name] = vscope->variable;
		varg.parentScope = scope.asWeak();
		varg.fieldOf = tup;
		pop(1);
		tup->name += "_Union";
		scopeStack.popBack();
		scope->type = tup;
		registerType(scope);
		return tup;
	} else return symbols.unions[types];
}

ATransformer::Result ATransformer::Context::transform(ATransformer& transformer, Node::Instance const& node) {
	return transformer.transform(*this, node);
}

ATransformer::Result ATransformer::Context::getExpression(Node::Instance const& node) {
	static auto expr = Expression();
	return transform(expr, node);
}

ATransformer::Result ATransformer::Context::getType(Node::Instance const& node) {
	static auto expr = TypeRequest();
	return transform(expr, node);
}

Namespace::TraitRef ATransformer::Context::getTrait(Node::Instance const& node) {
	static auto expr = TraitRequest();
	return transform(expr, node).scope->trait;
}

static Makai::String idName(usize const id) {
	return Makai::Format::pad(Makai::toString(id), '0', 16, CTL::Format::Justify::CFJ_LEFT);
}

void ATransformer::Context::registerType(Namespace::Instance const& ns) {
	static usize id = 0;
	if (!ns) return;
	root->subspaces["0__@Tx1_USER_TYPES"]->subspaces[Makai::toString("#", idName(++id), "::") + ns->name] = ns;
	addSymbol(ns);
	symbols.types[ns->type->metaID()] = ns->type;
}

void ATransformer::Context::addGlobalTrait(SymbolTable::GlobalTrait const& trait) {
	if (!trait.baseTrait) return;
	symbols.globalTraits.pushBack(trait);
	for (auto const& [_, type]: symbols.types)
		reifyGlobalTrait(trait, type);
}

void ATransformer::Context::reifyGlobalTrait(SymbolTable::GlobalTrait const& trait, Namespace::TypeRef const& type) {
	static usize id = 0;
	if (!type) return;
	if (trait.baseTrait && type->traits.contains(trait.baseTrait->name))
		return;
	auto const selfID = "__" + Makai::toString(id) + "xx_TSelf_" + type->name;
	declare(UTF8StringList::from("<rgt>::" + type->metaID() + Makai::toString("_rid", id++)));
	top()->subspaces[selfID] = type->scope.asStrong();
	Node::Instance prevSelf;
	if (trait.baseTrait) {
		prevSelf = trait.baseTrait->declaration->templateDecl->children.front();
		trait.baseTrait->declaration->templateDecl->children.front() = trait.selfConstraint;
	}
	auto const rargs = ReificationArgs::from(evaluate("Self = " + selfID));
	if (trait.baseTrait && reify(trait.baseTrait->declaration, rargs))
		reify(trait.declaration, rargs);
	else if (trait.declaration)
		reify(trait.declaration, rargs);
	if (trait.baseTrait)
		trait.baseTrait->declaration->templateDecl->children.front() = prevSelf;
}

void ATransformer::Context::extendWithTrait(Namespace::TraitRef const& trait, Namespace::TypeRef const& type, Node::Instance const& decl) {
	static usize id = 0;
	if (!(type && trait)) return;
	if (type->traits.contains(trait->name))
		error("Trait for this type has already been declared!", decl);
	auto const selfID = "__" + Makai::toString(id) + "xx_TSelf_" + type->name;
	declare(UTF8StringList::from("<extend-trait>::" + type->metaID() + Makai::toString("_rid", id++)));
	top()->subspaces[selfID] = type->scope.asStrong();
	Node::Instance prevSelf;
	auto const rargs = ReificationArgs::from(evaluate("Self = " + selfID));
	auto const result = reify(trait->declaration, rargs);
	if (!result)
		error("Trait Extension Error: " + result.error(), decl);
}

void ATransformer::Context::hydrateType(Namespace::TypeRef const& type) {
	for (auto const& gt: symbols.globalTraits)
		reifyGlobalTrait(gt, type);
}

void ATransformer::Context::registerFunction(Namespace::Instance const& ns) {
	static usize id = 0;
	if (!ns) return;
	root->subspaces["0__@Tx2_FUNCTIONS"]->subspaces[Makai::toString("#", idName(++id), "::") + ns->name] = ns;
}

void ATransformer::Context::registerImport(Namespace::Instance const& ns) {
	static usize id = 0;
	if (!ns) return;
	root->subspaces["0__@Tx0_IMPORTS"]->subspaces[Makai::toString("#", idName(++id), "::") + ns->name] = ns;
}

void ATransformer::Context::registerReification(Namespace::Instance const& ns) {
	static usize id = 0;
	if (!ns) return;
	root->subspaces["0__@Tx4_REIFICATIONS"]->subspaces[Makai::toString("#", idName(++id), "::") + ns->name] = ns;
}

ATransformer::Context::Context(): Intermediate() {
	using enum Core::BasicType;
	root->subspaces["0__@Tx0_IMPORTS"]		= Namespace::Instance::create("0__@Tx0_IMPORTS");
	root->subspaces["0__@Tx1_USER_TYPES"]	= Namespace::Instance::create("0__@Tx1_USER_TYPES");
	root->subspaces["0__@Tx2_FUNCTIONS"]	= Namespace::Instance::create("0__@Tx2_FUNCTIONS");
	root->subspaces["0__@Tx3_TRAITS"]		= Namespace::Instance::create("0__@Tx3_TRAITS");
	root->subspaces["0__@Tx4_REIFICATIONS"]	= Namespace::Instance::create("0__@Tx4_REIFICATIONS");
}

Node::Instance ATransformer::Context::evaluate(Makai::List<BaseContext::Axiom> const& eval) {
	BaseContext ctx;
	ctx.append(eval);
	auto const parse = Parser(ctx).parse();
	return parse;
}


Node::Instance ATransformer::Context::evaluate(Makai::UTF8String const& eval) {
	return evaluate(
		Lexer::CStyle::tokenize(eval)
			.value()
			.orElse({})
			.toList<BaseContext::Axiom>()
	);
}

using Rtd = Makai::Result<Namespace::Instance, Makai::String>;

Rtd ATransformer::Context::reify(Node::Instance const& node, Context::ReificationArgs const& targs) {
	static usize rid = 0;
	auto const tdecl = node->templateDecl;
	node->templateDecl = nullptr;
	auto const generic = templateFor(node);
	usize index = 0;
	Makai::UTF8Dictionary<bool> visited;
	List<KeyValuePair<UTF8String, Node::Instance>> set;
	declare(UTF8StringList::from("<reify>::" + node->name() + Makai::toString("_rid", rid++)));
	for (auto const& arg: targs) {
		if (index >= generic->names.size())
			continue;
		SymbolTable::Template::Parameter param;
		if (arg->content == Node::Content::AV2_TANC_ASSIGNMENT) {
			if (!generic->params.contains(arg->leftSide->base.text)) {
				pop(1);
				return Makai::String("Template parameter [" +arg->leftSide->base.text+ "] does not exist");
			}
			param = generic->params[arg->leftSide->base.text];
			if (visited.contains(param.name)) {
				pop(1);
				return Makai::String("Template parameter [" +param.name+ "] has already been set!");
			}
			visited[param.name] = true;
			set.pushBack({param.name, arg->rightSide});
		} else {
			while (visited.contains(generic->names[index]) && index < generic->names.size())
				++index;
			if (index >= generic->names.size())
				continue;
			param = generic->params[generic->names[index]];
			set.pushBack({param.name, arg});
		}
	}
	UTF8StringList missing;
	for (auto const& name: generic->names) {
		if (visited.contains(name))
			continue;
		else if (generic->params[name].defaultValue)
			set.pushBack({name, generic->params[name].defaultValue});
		else missing.pushBack(name);
	}
	if (missing.size()) {
		pop(1);
		return Makai::String("Missing arguments [" + missing.join(", ") + "] for template declaration!");
	}
	UTF8String reifyName = node->name();
	for (auto const& [name, decl]: set) {
		auto const& arg = generic->params[name];
		auto const scope = declare(UTF8StringList::from(name));
		if (arg.type->basic && arg.type->basic < Core::BasicType::AV2_BT_TYPEID) {
			auto const expr = getExpression(decl);
			if (expr.direct.isUndefined()) {
				pop(2);
				return Makai::String("Template parameter [" + name + "] may only accept direct expressions!");
			}
			auto const value = expr.direct;
			auto const type = *arg.type->basic;
			auto& var = *(scope->variable = scope->variable.create());
			var.context = ExecutionContext::AV2_TCB_EC_COMPILE;
			var.isConstant = true;
			var.passBy = "copy";
			var.type = arg.type;
			var.value = value;
			bool mismatched = false;
			switch (type) {
				using enum Core::BasicType;
				case AV2_BT_ANY: break;
				case AV2_BT_STRING: mismatched = !value.isString(); break;
				case AV2_BT_INT8:
				case AV2_BT_INT16:
				case AV2_BT_INT32:
				case AV2_BT_INT64:
				case AV2_BT_CHAR:		if (!(mismatched = !value.isNumber())) var.value = value.getSigned(); break;
				case AV2_BT_UINT8:
				case AV2_BT_UINT16:
				case AV2_BT_UINT32:
				case AV2_BT_UINT64:		if (!(mismatched = !value.isNumber())) var.value = value.getUnsigned(); break;
				case AV2_BT_REAL32:
				case AV2_BT_REAL64:
				case AV2_BT_REAL128:	if (!(mismatched = !value.isNumber())) var.value = value.getReal(); break;
				case AV2_BT_BOOL: var.value = value.getBoolean(); break;
				default: mismatched = true;
			}
			if (mismatched) {
				pop(2);
				return Makai::String("Type mismatch (Expected: [" + var.type->name + "], got [" + expr.type->name + "])!");
			}
			reifyName += ";" + name + "=value:" + value.toString();
		} else {
			auto const type = getType(decl);
			if (arg.type->basic != Core::BasicType::AV2_BT_TYPEID) {
				if (!type.type->derivedFrom(arg.type)) {
					pop(2);
					return Makai::String("Type for [" + name + "] does not derive from required type!");
				}
			}
			StringList missing;
			for (auto const& constraint: arg.constraints) {
				auto const refx = reify(constraint->node, ReificationArgs::from(decl));
				if (auto const out = satisfies(refx.value()->variable)) {
					if (!out.value())
						missing.pushBack(constraint->name);
				} else {
					pop(2);
					return Makai::String("Constraint [" + constraint->name + "] is a bad constraint!");
				}
			}
			if (missing.size()) {
				pop(2);
				return Makai::String("Template argument ["+ name + "] does not satisfy required constraint(s) [" + missing.join(", ") + "]!");
			}
			missing.clear();
			for (auto const& trait: arg.traits)
				if (!type.type->traits.contains(trait->node->name()))
					missing.pushBack(trait->name);
			if (missing.size()) {
				pop(2);
				return Makai::String("Template argument ["+ name + "] does not implement required trait(s) [" + missing.join(", ") + "]!");
			}
			scope->type = type.type;
			reifyName += ";" + name + "=type:" + type.type->name;
		}
		pop(1);
	}
	if (symbols.reifications.contains(reifyName)) {
		pop(1);
		return symbols.reifications[reifyName];
	}
	try {
		auto const reified = getExpression(node);
		registerReification(reified.scope);
		symbols.reifications[reifyName] = reified.scope;
		pop(1);
		node->templateDecl = tdecl;
		return reified.scope;
	} catch (Makai::Error::Generic const& e) {
		pop(1);
		node->templateDecl = tdecl;
		return e.report();
	}
}

SymbolTable::Template::Instance ATransformer::Context::templateFor(Node::Instance const& node) {
	if (symbols.templates.contains(node))
		return symbols.templates[node];
	auto const tdecl = node->templateDecl;
	node->templateDecl = nullptr;
	SymbolTable::Template::Instance generic =  generic.create(pathOf(node->leftSide).join("/") + node->name());
	generic->decl = node;
	for (auto& arg: tdecl->children) {
		if (arg->content == Node::Content::AV2_TANC_NAME) {
			SymbolTable::Template::Parameter param = {
				arg->base.text,
				basicType("type")
			};
			if (generic->params.contains(param.name))
				error("Redeclaration of template parameter!", arg);
			generic->params[param.name] = param;
			generic->names.pushBack(param.name);
		} else if (arg->leftSide->content == Node::Content::AV2_TANC_NAME) {
			SymbolTable::Template::Parameter param = {arg->leftSide->base.text};
			if (generic->params.contains(param.name))
				error("Redeclaration of template parameter!", arg);
			generic->names.pushBack(param.name);
			if (arg->content == Node::Content::AV2_TANC_DECLARATION) {
				if (!(
					arg->base.text == ":"
				||	arg->base.text == ":="
				)) error("Only variable-like declarations are allowed within template arguments!", arg);
				if (arg->middle) {
					auto const process = [&] (decltype(arg->middle) const& carg) {
						auto const texpr = getExpression(carg);
						if (!texpr.scope)
							error("Invalid template argument specifier!", carg);
						if (texpr.scope->type && !param.type)
							param.type = texpr.type;
						else if (texpr.scope->variable) {
							if (!(
								texpr.scope->variable->isCompiled()
							&&	texpr.scope->variable->value.isBoolean()
							)) error("Bad constraint declaration (not [kind] or [kind]-like)!", carg);
							param.constraints.pushBack(texpr.scope->variable);
						} else if (texpr.scope->trait)
							param.traits.pushBack(texpr.scope->trait);
						else if (texpr.scope->type && param.type)
							error("Redeclaration of derived type argument rule!", carg);
						else error("Invalid template argument rule declaration!", carg);
					};
					if (arg->middle->children.size())
						for (auto const& carg: arg->middle->children)
							process(carg);
					else process(arg->middle);
				}
				if (arg->rightSide) {
					param.defaultValue = arg->rightSide;
					if (arg->rightSide->content == Node::Content::AV2_TANC_VALUE && !arg->middle)
						param.type = getExpression(arg->rightSide).type;
				}
			}
			generic->params[param.name] = param;
			generic->names.pushBack(param.name);
		}
	}
	node->templateDecl = tdecl;
	symbols.templates[node] = generic;
	return generic;
}

Makai::Nullable<bool> ATransformer::Context::satisfies(Namespace::VariableRef const& constraint) {
	if (!(constraint && constraint->isCompiled()))
		return null;
	return constraint->value.getBoolean();
}

Namespace::TypeRef ATransformer::Context::metaInfoType() {
	static Namespace::TypeRef const type = [] {
		auto const t = type.create();
		t->name = "#symbol";
		t->flags.hasNoResult = true;
		t->scope = t->scope.create("#symbol");
		return t;
	} ();
	return type;
}

ATransformer::Result ATransformer::Context::info(Namespace::Instance const& ns) {
	String id = "";
	if (ns->property)		id = "prop@";
	else if (ns->type)		id = "type@";
	else if (ns->function)	id = "fn@";
	else if (ns->trait)		id = "trait@";
	else if (ns->variable)	id = "var@";
	else if (ns->attribute)	id = "attr@";
	else					id = "ns@";
	id += ns->metaID();
	return {.scope = ns, .type = metaInfoType(), .direct = id};
}

Makai::Function<File(Makai::UTF8String const&)> Import::importer = [] (auto const&) -> File {
	throw Error::InvalidAction("Missing importer!");
};
