#include "parser.hpp"
#include "resolver.hpp"

using namespace Makai::Anima::V2::Toolchain::Compiler::Breve;
using Type = Makai::Lexer::CStyle::TokenStream::Token::Type;
using enum Type;

Parser::Precedence Parser::precedenceOf(BaseContext::Axiom const& tok) {
	switch (tok.type) {
		using enum Parser::Precedence;
		case LTS_TT_IDENTIFIER: {
			if (!tok.strict) return AV2_TAPP_NONE;
			auto const id = tok.text;
			if (id == "and") return AV2_TAPP_LAND;
			else if (id == "or") return AV2_TAPP_LOR;
			else if (id == "xor") return AV2_TAPP_LXOR;
			else if (id == "pow") return AV2_TAPP_POW_ROOT;
			else if (id == "cross" || id == "fcross")
				return AV2_TAPP_CROSS_FCROSS;
			else if (id == "atan") return AV2_TAPP_ATAN2;
			else if (id == "as") return AV2_TAPP_CAST;
			else if (id == "is") return AV2_TAPP_TYPE_CHECK;
		}
		default: break;
		case LTS_TT_ASSIGN:
		case LTS_TT_ADD_ASSIGN:
		case LTS_TT_MUL_ASSIGN:
		case LTS_TT_SUB_ASSIGN:
		case LTS_TT_DIV_ASSIGN:
		case LTS_TT_MOD_ASSIGN:
		case LTS_TT_BIT_AND_ASSIGN:
		case LTS_TT_BIT_OR_ASSIGN:
		case LTS_TT_BIT_XOR_ASSIGN:
		case LTS_TT_BIT_SHIFT_LEFT_ASSIGN:
		case LTS_TT_BIT_SHIFT_RIGHT_ASSIGN: return AV2_TAPP_ASSIGN;
		case LTS_TT_MINUS:
		case LTS_TT_PLUS: return AV2_TAPP_ADD_SUB;
		case LTS_TT_STAR:
		case LTS_TT_FWD_SLASH:
		case LTS_TT_PERCENT: return AV2_TAPP_MUL_DIV_REM;
		case LTS_TT_BIT_SHIFT_RIGHT:
		case LTS_TT_BIT_SHIFT_LEFT: return AV2_TAPP_BIT_SHIFT;
		case LTS_TT_ORDER: return AV2_TAPP_ORDER;
		case LTS_TT_LESS_THAN:
		case LTS_TT_GREATER_THAN:
		case LTS_TT_COMPARE_GREATER_EQUALS:
		case LTS_TT_COMPARE_LESS_EQUALS: return AV2_TAPP_COMPARE;
		case LTS_TT_COMPARE_EQUALS:
		case LTS_TT_COMPARE_NOT_EQUALS: return AV2_TAPP_EQ_INEQ;
		case LTS_TT_BIT_XOR: return AV2_TAPP_BXOR;
		case LTS_TT_BIT_AND: return AV2_TAPP_BAND;
		case LTS_TT_BIT_OR: return AV2_TAPP_BOR;
		case LTS_TT_LOGIC_AND: return AV2_TAPP_LAND;
		case LTS_TT_LOGIC_OR: return AV2_TAPP_LOR;
		case LTS_TT_LOGIC_XOR: return AV2_TAPP_LXOR;
		case LTS_TT_INCREMENT:
		case LTS_TT_DECREMENT:
		case LTS_TT_DOT: return AV2_TAPP_PATH;
		case LTS_TT_COMMA: return AV2_TAPP_RHS_DECAY;
		case LTS_TT_NULL_DECAY: return AV2_TAPP_NULL_DECAY;
		case LTS_TT_STREAM_INSERT:
		case LTS_TT_STREAM_EXTRACT: return AV2_TAPP_INSERT_EXTRACT;
		case LTS_TT_CLOSE_BRACKET:
		case LTS_TT_OPEN_BRACKET:
		case LTS_TT_CLOSE_PAREN:
		case LTS_TT_OPEN_PAREN: return AV2_TAPP_FN_CALL;
		case LTS_TT_NAMESPACE_RESOLVE: return AV2_TAPP_FN_DECL;
	}
	return Parser::Precedence::AV2_TAPP_POSTFIX;
}

Parser::Parser(BaseContext& context): context(context) {
	// Basic prefixes
	MAKAILIB_DEBUGLN_FULL("Prefix parsers");
	prefix(
		"sizeof",
		"countof",
		"typeof",
		"sin",
		"cos",
		"tan",
		"asin",
		"acos",
		"atan",
		"sinh",
		"cosh",
		"tanh",
		"log2",
		"log10",
		"ln",
		"sqrt",
		"not",
		"return",
		"error",
		"ref",
		"move",
		"copy",
		"likely",
		"unlikely",
		LTS_TT_PLUS,
		LTS_TT_MINUS,
		LTS_TT_LOGIC_NOT,
		LTS_TT_BIT_NOT,
		LTS_TT_INCREMENT,
		LTS_TT_DECREMENT,
		LTS_TT_STREAM_EXTRACT
	);
	// Basic infixes
	MAKAILIB_DEBUGLN_FULL("Infix parsers");
	infix(LTS_TT_PLUS, false);
	infix(LTS_TT_MINUS, false);
	infix(LTS_TT_DIVIDE, false);
	infix(LTS_TT_STAR, false);
	infix(LTS_TT_MODULO, false);
	infix(LTS_TT_AMP, false);
	infix(LTS_TT_PIPE, false);
	infix(LTS_TT_RAISE, false);
	infix(LTS_TT_LOGIC_AND, false);
	infix(LTS_TT_LOGIC_OR, false);
	infix(LTS_TT_LOGIC_XOR, false);
	infix(LTS_TT_LESS_THAN, false);
	infix(LTS_TT_GREATER_THAN, false);
	infix(LTS_TT_COMPARE_LESS_EQUALS, false);
	infix(LTS_TT_COMPARE_GREATER_EQUALS, false);
	infix(LTS_TT_COMPARE_EQUALS, false);
	infix(LTS_TT_COMPARE_NOT_EQUALS, false);
	infix(LTS_TT_STREAM_INSERT, false);
	infix(LTS_TT_ORDER, false);
	infix("atan", false);
	infix("cross", false);
	infix("fcross", false);
	infix("is", false);
	infix("pow", false);
	infix("and", false);
	infix("or", false);
	infix("xor", false);
	// Basic postfixes
	MAKAILIB_DEBUGLN_FULL("Postfix parsers");
	postfix(
		LTS_TT_INCREMENT,
		LTS_TT_DECREMENT
	);
	// Direct resolutions
	MAKAILIB_DEBUGLN_FULL("Direct parsers");
	direct(
		LTS_TT_IDENTIFIER,
		LTS_TT_INTEGER,
		LTS_TT_DOUBLE_QUOTE_STRING,
		LTS_TT_SINGLE_QUOTE_STRING,
		LTS_TT_BACKTICK_STRING,
		LTS_TT_JP_SINGLE_QUOTE_STRING,
		LTS_TT_JP_DOUBLE_QUOTE_STRING,
		LTS_TT_FR_SINGLE_QUOTE_STRING,
		LTS_TT_FR_DOUBLE_QUOTE_STRING,
		LTS_TT_REAL
	);
	// Advanced prefixes
	MAKAILIB_DEBUGLN_FULL("Advanced prefix parsers");
	add(LTS_TT_OPEN_PAREN, prefixes, new SubExpressionResolver());
	add(LTS_TT_OPEN_CURLY, prefixes, new BlockResolver());
	add(LTS_TT_OPEN_BRACKET, prefixes, new ArrayResolver());
	add("asm", prefixes, new InlineMinimaResolver());
	add("if", prefixes, new BranchResolver());
	add("unless", prefixes, new BranchResolver());
	add("repeat", prefixes, new LoopResolver());
	add("do", prefixes, new LoopResolver());
	add("while", prefixes, new LoopResolver());
	add("for", prefixes, new LoopResolver());
	add("extend", prefixes, new ExtensionResolver());
	add("import", prefixes, new ImportResolver());
	add("trait", prefixes, new TraitDeclResolver());
	add("module", prefixes, new NamedBlockDeclResolver(true, false));
	add("struct", prefixes, new NamedBlockDeclResolver(false, true));
	add("enum", prefixes, new EnumResolver());
	add("prop", prefixes, new PropertyDeclResolver());
	//add("makeop", prefixes, new DynamicOperatorDeclResolver());
	//add("makeop", prefixes, new DynamicOperatorDeclResolver());
	//add("makeop", prefixes, new DynamicOperatorDeclResolver());
	add(LTS_TT_AT, prefixes, new AttributeResolver());
	add("using", prefixes, new UsingResolver());
	add("true", prefixes, new SpecialDirectResolver());
	add("false", prefixes, new SpecialDirectResolver());
	add("null", prefixes, new SpecialDirectResolver());
	add("drop", prefixes, new DropExpressionResolver());
	add("new", prefixes, new CreateExpressionResolver());
	add(LTS_TT_QUESTION, prefixes, new NullableDeclResolver());
	add("maybe", prefixes, new NullableDeclResolver());
	add("await", prefixes, new AwaitExpressionResolver());
	add("switch", prefixes, new SwitchResolver());
	add("match", prefixes, new MatchResolver());
	add("get", prefixes, new GetterResolver());
	add("set", prefixes, new SetterResolver());
	add("halt", prefixes, new ExitResolver());
	add("exit", prefixes, new ExitResolver());
	add("break", prefixes, new ExitResolver());
	add("continue", prefixes, new ExitResolver());
	add("with", prefixes, new ReificationResolver());
	add("join", prefixes, new UnionResolver());
	add("prove", prefixes, new ProofResolver());
	add("assert", prefixes, new AssertionResolver());
	add("kind", prefixes, new KindResolver());
	add("defer", prefixes, new DeferResolver());
	add(LTS_TT_SHARP, prefixes, new PromotionResolver());
	add(LTS_TT_DOLLAR, prefixes, new StringInterpolationResolver());
	add(LTS_TT_TEMPLATE_BEGIN, prefixes, new ExpandAfterResolver());
	// Advanced infixes
	MAKAILIB_DEBUGLN_FULL("Advanced infix parsers");
	add("when", infixes, new InlineIfElseResolver());
	add("except", infixes, new InlineIfElseResolver());
	add(LTS_TT_NAMESPACE_RESOLVE, infixes, new FunctionDeclResolver());
	add(LTS_TT_NULL_DECAY, infixes, new EmptyDecayResolver());
	add(LTS_TT_DOT, infixes, new PathResolver());
	add(LTS_TT_NULL_ACCESS, infixes, new PathResolver());
	add(LTS_TT_DECLARE, infixes, new VariableDeclResolver());
	add(LTS_TT_COLON, infixes, new VariableDeclResolver());
	add(LTS_TT_OPEN_PAREN, infixes, new FunctionCallResolver());
	add(LTS_TT_BANG, infixes, new FunctionCallResolver());
	add(LTS_TT_OPEN_BRACKET, infixes, new ArrayResolver(Parser::Precedence::AV2_TAPP_PATH));
	add(LTS_TT_EQUALS, infixes, new AssignmentResolver());
	add(LTS_TT_ADD_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_SUB_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_MUL_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_DIV_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_MOD_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_BIT_AND_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_BIT_OR_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_BIT_XOR_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_BIT_SHIFT_LEFT_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_BIT_SHIFT_RIGHT_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_NULL_ASSIGN, infixes, new AssignmentResolver());
	add(LTS_TT_ELLIPSIS, infixes, new ExpansionResolver());
	add(LTS_TT_RANGE, infixes, new RangeResolver());
	add(LTS_TT_LAMBDA, infixes, new LambdaResolver());
	add(LTS_TT_LITTLE_ARROW, infixes, new FunctionPrototypeResolver());
	add("as", infixes, new CastResolver());
	add("try", infixes, new TryResolver());
	MAKAILIB_DEBUGLN_FULL("Done!");
}

static bool isString(Makai::Lexer::CStyle::TokenStream::Token::Type const t) {
	return (
		t == LTS_TT_BACKTICK_STRING
	||	t == LTS_TT_SINGLE_QUOTE_STRING
	||	t == LTS_TT_DOUBLE_QUOTE_STRING
	||	t == LTS_TT_FR_SINGLE_QUOTE_STRING
	||	t == LTS_TT_FR_DOUBLE_QUOTE_STRING
	||	t == LTS_TT_JP_SINGLE_QUOTE_STRING
	||	t == LTS_TT_JP_DOUBLE_QUOTE_STRING
	);
}

Node::Instance Parser::nextExpression(Parser::Precedence precedence) {
	if (context.empty()) {
		MAKAILIB_DEBUGLN_FULL("End-of-File Reached!?");
		return nullptr;
	}
	auto tok = context.next().token();
	if (tok.type == LTS_TT_INVALID) {
		MAKAILIB_DEBUGLN_FULL("Invalid Token!?");
		return nullptr;
	}
	if (tok.type == LTS_TT_SEMICOLON)
		return nullptr;
	if (
		tok.type == LTS_TT_LINE_COMMENT
	or	tok.type == LTS_TT_BLOCK_COMMENT
	or	tok.type == LTS_TT_SHEBANG
	) {
		while (
			context.peek().type == LTS_TT_LINE_COMMENT
		or	context.peek().type == LTS_TT_BLOCK_COMMENT
		or	context.peek().type == LTS_TT_SHEBANG
		) context.next();
		if (context.empty())
			return nullptr;
		return nextExpression(precedence);
	}
	Node::Instance lhs;
	MAKAILIB_DEBUGLN_FULL("Prefix: ", tok.text);
	if (!isString(tok.type) && prefixes.contains(tok.text))
		lhs = prefixes[tok.text]->resolve(*this, null, tok);
	else if (directs.contains(tok.type))
		lhs = directs[tok.type]->resolve(*this, null, tok);
	else context.error("Invalid expression!");
	if (context.empty())
		return lhs;
	if (context.token().type == LTS_TT_SEMICOLON) {
		context.next();
		return lhs;
	}
	MAKAILIB_DEBUGLN_FULL("Next token: [", context.peek().text, "]");
	MAKAILIB_DEBUGLN_FULL("Is infix? ", infixes.contains(context.peek().text));
	if (!infixes.contains(context.peek().text))
		return lhs;
	MAKAILIB_DEBUGLN_FULL("Infix!");
	do {
		tok = context.next().token();
		MAKAILIB_DEBUGLN_FULL("Resolving infix for: '", tok.text, "' :: (", tok.at.line, " : ", tok.at.column, ")");
		lhs = infixes[tok.text]->resolve(*this, lhs, tok);
		MAKAILIB_DEBUGLN_FULL("Infix Followup: ", context.peek().text);
	} while (precedence < currentPrecedence());
	return lhs;
}

Node::Instance Parser::parse() {
	Node::Instance root = Node::Instance::create();
	while (context.peek().type != LTS_TT_INVALID) {
		auto const expr = nextExpression();
		if (!expr) break;
		root->children.pushBack(expr);
	}
	return root;
}

Parser::Precedence Parser::currentPrecedence() {
	auto const tok = context.peek();
	if (!infixes.contains(tok.text))
		return Parser::Precedence::AV2_TAPP_NONE;
	return infixes[tok.text]->precedence;
}

void Parser::direct(BaseContext::Axiom::Type const op) {
	directs[op] = new DirectResolver();
}

void Parser::prefix(BaseContext::Axiom::Type const op) {
	add(BaseContext::Axiom::asName(op), prefixes, new PrefixResolver());
}

void Parser::infix(BaseContext::Axiom::Type const op, bool const rightToLeft) {
	BaseContext::Axiom ax;
	ax.type = op;
	ax.strict = false;
	add(BaseContext::Axiom::asName(op), infixes, new InfixResolver(precedenceOf(ax), rightToLeft));
}

void Parser::postfix(BaseContext::Axiom::Type const op) {
	add(BaseContext::Axiom::asName(op), infixes, new PostfixResolver());
}

void Parser::prefix(UTF8String const& op) {
	add(op, prefixes, new PrefixResolver());
}

void Parser::infix(UTF8String const& op, bool const rightToLeft) {
	BaseContext::Axiom ax;
	ax.type = LTS_TT_IDENTIFIER;
	ax.strict = true;
	ax.value = op.toString();
	ax.text = op;
	add(op, infixes, new InfixResolver(precedenceOf(ax), rightToLeft));
}

void Parser::postfix(UTF8String const& op) {
	add(op, infixes, new PostfixResolver());
}

void Parser::add(BaseContext::Axiom::Type const op, OperatorBank& bank, Instance<AResolver> const& resolver) {
	add(BaseContext::Axiom::asName(op), bank, resolver);
}

void Parser::add(Makai::UTF8String const op, OperatorBank& bank, Instance<AResolver> const& resolver) {
	if (bank.contains(op))
		throw Makai::Error::FailedAction(
			"Attempt to add duplicate of operator \""+ op + "\"!",
			CTL_CPP_PRETTY_SOURCE
		);
	bank[op] = resolver;
}

Parser::~Parser() {
}
