#include "resolver.hpp"

using namespace Makai::Anima::V2::Toolchain::Compiler::Breve;
using Type = Makai::Lexer::CStyle::TokenStream::Token::Type;
using enum Type;

Node::Instance EmptyResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving empty expression...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_EMPTY;
	MAKAILIB_DEBUGLN_FULL("Empty:DONE!");
	return result;
}

Node::Instance EnumResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving enumeration expression...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_DECLARATION;
	auto const decl = parser.nextExpression();
	MAKAILIB_DEBUGLN_FULL("Enum has type? ", decl->base.type == LTS_TT_COLON);
	if (decl->base.type == LTS_TT_COLON) {
		result->leftSide = decl->leftSide;
		result->middle = decl->rightSide ? decl->rightSide : decl->middle;
	} else result->leftSide = decl;
	result->rightSide = parser.nextExpression();
	MAKAILIB_DEBUGLN_FULL("Enum:DONE!");
	return result;
}

Node::Instance DirectResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving direct expression...");
	MAKAILIB_DEBUGLN_FULL("######## Value: ", token.value ? token.value.toString() : token.text.toString());
	auto tok = token;
	auto isIdentifier = parser.context.type() == LTS_TT_IDENTIFIER;
	Node::Instance result = Node::Instance::create();
	if (token.text == "_")
		tok.value = (tok.text = "::<ignored>" + tok.text + result->name()).toString();
	result->base = tok;
	result->value = tok.value;
	result->content = isIdentifier ? Node::Content::AV2_TANC_NAME : Node::Content::AV2_TANC_VALUE;
	MAKAILIB_DEBUGLN_FULL("Direct:DONE!");
	return result;
}

Node::Instance SpecialDirectResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving special direct expression...");
	MAKAILIB_DEBUGLN_FULL("######## Value: ", token.text);
	Node::Instance result = Node::Instance::create();
	result->base = token;
	auto const id = token.text;
	if (id == "true")		result->value = true;
	else if (id == "false")	result->value = false;
	else if (id == "null")	result->value = null;
	result->content = Node::Content::AV2_TANC_VALUE;
	MAKAILIB_DEBUGLN_FULL("Direct:DONE!");
	return result;
}

Node::Instance PrefixResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving prefix expression [", token.text, "]...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->leftSide = parser.nextExpression(precedence);
	result->content = Node::Content::AV2_TANC_PREFIX_OP;
	MAKAILIB_DEBUGLN_FULL("Prefix:DONE!");
	return result;
}

Node::Instance ExitResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_EXIT;
	return result;
}

Node::Instance InfixResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving infix expression [", token.text, "]...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->leftSide = leftSide;
	result->rightSide = parser.nextExpression(precedence);
	result->content = Node::Content::AV2_TANC_INFIX_OP;
	MAKAILIB_DEBUGLN_FULL("Infix:DONE!");
	return result;
}

Node::Instance PostfixResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving postfix expression [", token.text, "]...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->leftSide = leftSide;
	result->content = Node::Content::AV2_TANC_POSTFIX_OP;
	MAKAILIB_DEBUGLN_FULL("Postfix:DONE!");
	return result;
}

Node::Instance CastResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving cast [", token.text, "]...");
	Node::Instance result = Node::Instance::create();
	bool unsafe = false;
	if (parser.context.peek().text == "fatal") {
		unsafe = true;
		parser.context.next();
	}
	result->base = token;
	result->leftSide = leftSide;
	result->rightSide = parser.nextExpression(precedence);
	result->content = unsafe ? Node::Content::AV2_TANC_UNSAFE_CAST : Node::Content::AV2_TANC_CAST;
	MAKAILIB_DEBUGLN_FULL("Cast:DONE!");
	return result;
}

Node::Instance NullableDeclResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving nullable declaration expression [", token.text, "]...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->leftSide = parser.nextExpression();
	result->content = Node::Content::AV2_TANC_NULLABLE_DECL;
	MAKAILIB_DEBUGLN_FULL("NullableDecl:DONE!");
	return result;
}

Node::Instance InlineMinimaResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving inline assembly expression...");
	Node::Instance result = Node::Instance::create();
	result->content = Node::Content::AV2_TANC_INLINE_MINIMA;
	result->base = token;
	parser.context.expectNext(LTS_TT_OPEN_CURLY).next();
	while (!parser.context.has(LTS_TT_CLOSE_CURLY)) {
		result->interject.pushBack(parser.context.token());
		parser.context.next();
	}
	MAKAILIB_DEBUGLN_FULL("Assembly:DONE!");
	return result;
}

Node::Instance InlineIfElseResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving inline if-else expression...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->leftSide = leftSide;
	result->middle = parser.nextExpression(precedence);
	parser.context.expectNext(LTS_TT_IDENTIFIER, "'else'");
	if (parser.context.value().getString() != "else")
		parser.context.error("Expected 'else' here!");
	result->rightSide = parser.nextExpression(precedence);
	result->content = Node::Content::AV2_TANC_INLINE_IF_ELSE;
	MAKAILIB_DEBUGLN_FULL("<inline-if-else>");
	MAKAILIB_DEBUGLN_FULL("Condition: ", result->middle->base.text);
	MAKAILIB_DEBUGLN_FULL("If-True: ", result->leftSide->base.text);
	MAKAILIB_DEBUGLN_FULL("If-False: ", result->rightSide->base.text);
	MAKAILIB_DEBUGLN_FULL("</inline-if-else>");
	MAKAILIB_DEBUGLN_FULL("IfElse:DONE!");
	return result;
}

Node::Instance SubExpressionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving sub-expression...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_BLOCK;
	while (true) {
		if (parser.context.peek().type == (LTS_TT_CLOSE_PAREN)) {
			parser.context.next();
			break;
		}
		result->children.pushBack(parser.nextExpression());
		if (parser.context.peek().type == (LTS_TT_CLOSE_PAREN)) {
			parser.context.next();
			break;
		}
		parser.context.expectNext(LTS_TT_COMMA);
		if (parser.context.peek().type == LTS_TT_CLOSE_PAREN)
			parser.context.error("Expected expression after the comma!");
	}
	parser.context.expect(LTS_TT_CLOSE_PAREN);
	MAKAILIB_DEBUGLN_FULL("SubExpression:DONE!");
	if (parser.context.peek().type == (LTS_TT_LITTLE_ARROW)) {
		result->content = Node::Content::AV2_TANC_FN_PROTOTYPE;
		result->leftSide = parser.nextExpression();
	}
	return result;
}

Node::Instance FunctionCallResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	MAKAILIB_DEBUGLN_FULL("Resolving function call expression...");
	if (!leftSide)
		parser.context.error("["+Makai::toString(__LINE__)+"] INTERNAL_ERROR :: Uh oh, hehe :D");
	result->base = token;
	result->leftSide = leftSide;
	result->content = Node::Content::AV2_TANC_FN_CALL;
	if (token.type != LTS_TT_OPEN_PAREN)
		return result;
	while (true) {
		if (parser.context.peek().type == (LTS_TT_CLOSE_PAREN)) {
			parser.context.next();
			break;
		}
		result->children.pushBack(parser.nextExpression());
		if (!result->children.back())
			parser.context.error("[" + Makai::toString(__LINE__) + "] INTERNAL_ERROR :: Oops :/");
		MAKAILIB_DEBUGLN_FULL(":::::: Argument: ", result->children.back()->base.text);
		MAKAILIB_DEBUGLN_FULL(":::::: Followup: ", parser.context.peek().text);
		if (parser.context.peek().type == (LTS_TT_CLOSE_PAREN)) {
			MAKAILIB_DEBUGLN_FULL("No more arguments!");
			parser.context.next();
			break;
		}
		parser.context.expectNext(LTS_TT_COMMA);
		if (parser.context.peek().type == LTS_TT_CLOSE_PAREN)
			parser.context.error("Expected expression after the comma!");
	}
	parser.context.expect(LTS_TT_CLOSE_PAREN);
	MAKAILIB_DEBUGLN_FULL("FunctionCall:DONE!");
	return result;
}

Node::Instance BlockResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving block expression...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	while (true) {
		if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
			parser.context.next();
			break;
		}
		MAKAILIB_DEBUGLN_FULL("!!!!!!!!!!!!!!!!!!!!!! Resolving block statement...");
		result->children.pushBack(parser.nextExpression());
		MAKAILIB_DEBUGLN_FULL("!!!!!!!!!!!!!!!!!!!!!! Block:Statement:DONE!");
		if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
			parser.context.next();
			break;
		}
	}
	parser.context.expect(LTS_TT_CLOSE_CURLY);
	result->content = Node::Content::AV2_TANC_BLOCK;
	MAKAILIB_DEBUGLN_FULL("Block:DONE!");
	return result;
}

Node::Instance ArrayResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving array expression...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	if (leftSide)
		result->leftSide = leftSide;
	while (true) {
		if (parser.context.peek().type == (LTS_TT_CLOSE_BRACKET)) {
			parser.context.next();
			break;
		}
		result->children.pushBack(parser.nextExpression(precedence));
		if (parser.context.peek().type == (LTS_TT_CLOSE_BRACKET)) {
			parser.context.next();
			break;
		}
		parser.context.expectNext(LTS_TT_COMMA);
		if (parser.context.peek().type == LTS_TT_CLOSE_BRACKET)
			parser.context.error("Expected expression after the comma!");
	}
	if (result->children.size())
		result->rightSide = result->children.front();
	parser.context.expect(LTS_TT_CLOSE_BRACKET);
	result->content = leftSide ? Node::Content::AV2_TANC_SUBSCRIPT : Node::Content::AV2_TANC_ARRAY;
	MAKAILIB_DEBUGLN_FULL("Array:DONE!");
	return result;
}

Node::Instance BranchResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving branch expression...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_BRANCH;
	result->value = token.text.toString();
	result->middle		= parser.nextExpression();
	result->leftSide	= parser.nextExpression();
	if (parser.context.peek().text == "else") {
		parser.context.next();
		result->rightSide = parser.nextExpression();
	}
	MAKAILIB_DEBUGLN_FULL("Branch:DONE!");
	return result;
}

Node::Instance LoopResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_LOOP;
	result->value = null;
	if (token.text == "do") {
		result->rightSide	= parser.nextExpression();
		if (parser.context.peek().text == "while") {
			parser.context.next();
			result->leftSide = parser.nextExpression();
		}
	} else if (token.text == "for") {
		result->leftSide	= parser.nextExpression();
		if (result->leftSide->content != Node::Content::AV2_TANC_NAME)
			parser.context.error("Expected variable name here!");
		parser.context.expectNext(LTS_TT_BIG_ARROW);
		result->middle = parser.nextExpression();
		result->rightSide	= parser.nextExpression();
	} else if (token.text == "repeat") {
		result->leftSide	= parser.nextExpression();
		if (parser.context.peek().type == LTS_TT_BIG_ARROW) {
			result->middle = result->leftSide;
			parser.context.next();
			result->leftSide = parser.nextExpression();
		}
		result->rightSide	= parser.nextExpression();
	} else {
		result->leftSide	= parser.nextExpression();
		result->rightSide	= parser.nextExpression();
	}
	return result;
}

Node::Instance ImportResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	MAKAILIB_DEBUGLN_FULL("Resolving import expression...");
	result->base = token;
	result->content = Node::Content::AV2_TANC_IMPORT;
	result->value = token.text.toString();
	if (
		parser.context.peek().text == "string"
	or	parser.context.peek().text == "bytes"
	) {
		auto const importType = parser.context.next().token().text;
		auto const importValue = parser.nextExpression();
		if (!(importValue->content == Node::Content::AV2_TANC_VALUE and importValue->value.isString()))
			parser.context.error("Expected file path here!");
		auto const path = importValue->value.getString();
		if (!(Makai::OS::FS::exists(path) && !Makai::OS::FS::isDirectory(path)))
			parser.context.error("File [\"" + path + "\"] does not exist!");
		if (importType == "string")		importValue->value = Makai::File::getText(path);
		else if (importType == "bytes")	importValue->value = Makai::File::getBinary(path);
		return importValue;
	}
	MAKAILIB_DEBUGLN_FULL("Follows: ", parser.context.token().text);
	MAKAILIB_DEBUGLN_FULL("Follows: ", parser.context.peek().text);
	if (parser.context.type() == LTS_TT_DOT) {
		MAKAILIB_DEBUGLN_FULL("Here!");
		parser.context.next();
	}
	result->leftSide = parser.nextExpression();
	return result;
}

Node::Instance AssignmentResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_ASSIGNMENT;
	if (leftSide->content == Node::Content::AV2_TANC_SUBSCRIPT) {
		result->leftSide = leftSide->leftSide;
		result->middle = leftSide->rightSide;
	} if (leftSide->content == Node::Content::AV2_TANC_PATH) {
		result->leftSide = leftSide;
		result->forAssignment = true;
	} else result->leftSide = leftSide;
	result->rightSide = parser.nextExpression();
	return result;
}

Node::Instance ExtensionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_TYPE_EXTENSION;
	result->leftSide = parser.nextExpression();
	if (result->leftSide->content == Node::Content::AV2_TANC_ARRAY) {
		result->templateDecl = leftSide;
		result->leftSide = parser.nextExpression();
	}
	if (!result->leftSide->isPathOrName())
		parser.context.error("Invalid expression for extension!");
	if (parser.context.peek().type == LTS_TT_IDENTIFIER) {
		auto const id = parser.context.peek().value.getString();
		if (
			id == "with"
		or	id == "not"
		) {
			parser.context.next();
			result->middle = parser.nextExpression();
			if (id == "not") {
				result->value = true;
				return result;
			}
		}
	}
	result->rightSide = parser.nextExpression();
	if (!result->rightSide->isDeclarationOrBlock())
		parser.context.error("Expected declaration or code block here!");
	return result;
}

Node::Instance AttributeResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_ATTRIBUTE;
	result->leftSide = parser.nextExpression();
	if (!result->leftSide)
		parser.context.error("Unexpected end-of-file!");
	if (!(
		result->leftSide->isPathOrName()
	||	result->leftSide->content == Node::Content::AV2_TANC_ARRAY
	||	result->leftSide->content == Node::Content::AV2_TANC_FN_CALL
	)) parser.context.error("Expected single-attribute or attribute list here!");
	result->rightSide = parser.nextExpression();
	return result;
}

Node::Instance FunctionPrototypeResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_DECLARATION;
	if (leftSide) {
		if (
			leftSide->content == Node::Content::AV2_TANC_NAME
		or	(leftSide->content == Node::Content::AV2_TANC_DECLARATION && leftSide->base.type == LTS_TT_COMMA)
		or	(leftSide->content == Node::Content::AV2_TANC_ASSIGNMENT && leftSide->base.type == LTS_TT_EQUALS)
		) result->children.pushBack(leftSide);
		else if (leftSide->content == Node::Content::AV2_TANC_BLOCK && leftSide->base.type == LTS_TT_OPEN_PAREN)
			result->children = leftSide->children;
		else parser.context.error("Expected parenthesized arguments here!");
		result->leftSide = parser.nextExpression();
		return result;
	}
	MAKAILIB_DEBUGLN_FULL("Resolving function prototype expression...");
	parser.context.expectNext(LTS_TT_OPEN_PAREN);
	auto const tdecl = Node::Instance::create();
	while (true) {
		if (parser.context.peek().type == (LTS_TT_CLOSE_PAREN)) {
			parser.context.next();
			break;
		}
		MAKAILIB_DEBUGLN_FULL(">>>>>>>>>>>> Argument");
		result->children.pushBack(parser.nextExpression(precedence));
		if (result->children.back()->templateDecl) {
			tdecl->children.appendBack(result->children.back()->templateDecl->children);
			result->children.back()->templateDecl = nullptr;
		}
		MAKAILIB_DEBUGLN_FULL("<<<<<<<<<<<< Follows: ", parser.context.peek().text);
		if (parser.context.peek().type == (LTS_TT_CLOSE_PAREN)) {
			parser.context.next();
			break;
		}
		parser.context.expectNext(LTS_TT_COMMA);
		if (parser.context.peek().type == LTS_TT_CLOSE_PAREN)
			parser.context.error("Expected expression after the comma!");
	}
	if (tdecl->children.size()) {
		if (result->templateDecl)
			result->templateDecl->children.appendBack(tdecl->children);
		else result->templateDecl = tdecl;
	}
	parser.context.expect(LTS_TT_CLOSE_PAREN);
	MAKAILIB_DEBUGLN_FULL("FunctionPrototype:Arguments:DONE!");
	if (parser.context.peek().type == LTS_TT_LITTLE_ARROW) {
		MAKAILIB_DEBUGLN_FULL("Resolving result type...");
		parser.context.next();
		result->leftSide = parser.nextExpression();
		MAKAILIB_DEBUGLN_FULL("FunctionPrototype:Result:DONE!");
	}
	MAKAILIB_DEBUGLN_FULL("FunctionPrototype:DONE!");
	return result;
}

Node::Instance VariableDeclResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving variable declaration expression...");
	Node::Instance result = Node::Instance::create();
	result->content = Node::Content::AV2_TANC_DECLARATION;
	result->base = token;
	if (leftSide->content == Node::Content::AV2_TANC_SUBSCRIPT) {
		result->leftSide = leftSide->leftSide;
		result->templateDecl = leftSide;
	} else result->leftSide = leftSide;
	if (token.type == LTS_TT_ASSIGN)
		result->rightSide = parser.nextExpression();
	else if (token.type == LTS_TT_DECLARE)
		result->rightSide = parser.nextExpression();
	else {
		if (parser.context.peek().text == "kind") {
			if (!result->templateDecl)
				result->templateDecl = Node::Instance::create();
			auto const tdecl = Node::Instance::create();
			tdecl->content = Node::Content::AV2_TANC_DECLARATION;
			tdecl->leftSide = Node::Instance::create();
			tdecl->leftSide->content = Node::Content::AV2_TANC_NAME;
			tdecl->leftSide->value = result->leftSide->name().toString() + "Type" + tdecl->name();
			tdecl->rightSide = Node::Instance::create();
			tdecl->rightSide = parser.nextExpression(precedence);
			result->templateDecl->children.pushBack(tdecl);
		}
		auto const v = parser.nextExpression(precedence);
		if (v->content == Node::Content::AV2_TANC_ASSIGNMENT) {
			result->middle = v->leftSide;
			result->rightSide = v->rightSide;
		} else if (
			v->content == Node::Content::AV2_TANC_RANGE
		or	v->content == Node::Content::AV2_TANC_EXPANSION
		) {
			result->content = Node::Content::AV2_TANC_ITERATION;
			result->middle = v->leftSide;
			result->rightSide = v->rightSide;
		} else {
			result->middle = v;
		}
	}
	MAKAILIB_DEBUGLN_FULL("VariableDecl:DONE!");
	return result;
}

Node::Instance TemplateDeclResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->content = Node::Content::AV2_TANC_DECLARATION;
	result->base = token;
	// TODO: This
	return result;
}

Node::Instance TraitDeclResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	auto const nbd = NamedBlockDeclResolver().resolve(parser, leftSide, token);
	if (!nbd->templateDecl) {
		auto const tdecl = Node::Instance::create();
		tdecl->leftSide		= nbd->leftSide;
		nbd->templateDecl	= tdecl;
	}
	auto const tself = Node::Instance::create();
	tself->base.text = "Self";
	tself->value = "Self";
	tself->content = Node::Content::AV2_TANC_NAME;
	if (nbd->templateDecl->children.size())
		nbd->templateDecl->children.insert(0, tself);
	else nbd->templateDecl->children.pushBack(tself);
	return nbd;
}

Node::Instance NamedBlockDeclResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving named block expression...");
	Node::Instance result = Node::Instance::create();
	result->content = Node::Content::AV2_TANC_DECLARATION;
	result->base = token;
	auto name = parser.nextExpression();
	if (optionalName && name->isBlock()) {
		result->rightSide = name;
		MAKAILIB_DEBUGLN_FULL("NamedBlock:DONE!");
		return result;
	} else if (canInherit && name->content == Node::Content::AV2_TANC_DECLARATION) {
		if (name->base.text != ":")
			parser.context.error("Invalid inheritance expression!");
		MAKAILIB_DEBUGLN_FULL("+++++++++++++++ DECL::LHS is ", Node::asString(name->leftSide->content));
		MAKAILIB_DEBUGLN_FULL("+++++++++++++++ DECL::LHS = ", name->leftSide->base.text);
		MAKAILIB_DEBUGLN_FULL("+++++++++++++++ DECL::MHS is ", Node::asString(name->middle->content));
		MAKAILIB_DEBUGLN_FULL("+++++++++++++++ DECL::MHS = ", name->middle->base.text);
		if (name->leftSide->content == Node::Content::AV2_TANC_SUBSCRIPT) {
			result->templateDecl	= name->leftSide;
			result->leftSide		= name->leftSide->leftSide;
			result->middle			= name->middle;
		} else if (!name->leftSide->isPathOrName())
			parser.context.error("Expected name or path here!");
		else {
			result->middle		= name->middle;
			result->leftSide	= name->leftSide;
		}
	} else if (name->content == Node::Content::AV2_TANC_SUBSCRIPT) {
		result->templateDecl	= name;
		result->leftSide		= name->leftSide;
	} else if (!name->isPathOrName())
		parser.context.error("Expected path or name here!");
	else result->leftSide = name;
	if (parser.context.peek().type != LTS_TT_OPEN_CURLY)
		parser.context.error("Expected block expression here!");
	result->rightSide = parser.nextExpression();
	MAKAILIB_DEBUGLN_FULL("NamedBlock:DONE!");
	return result;
}

Node::Instance FunctionDeclResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving function declaration expression...");
	Node::Instance result = Node::Instance::create();
	result->content = Node::Content::AV2_TANC_DECLARATION;
	result->base = token;
	if (leftSide->content == Node::Content::AV2_TANC_SUBSCRIPT) {
		result->templateDecl	= leftSide;
		result->leftSide		= leftSide->leftSide;
	} else result->leftSide = leftSide;
	if (parser.context.peek().type == LTS_TT_OPEN_BRACKET) {
		MAKAILIB_DEBUGLN_FULL("Templated function");
		parser.context.next();
		result->templateDecl = ArrayResolver().resolve(parser, null, {});
	}
	if (parser.context.peek().type == LTS_TT_OPEN_CURLY) {
		auto const fproto = result->middle = Node::Instance::create();
		fproto->content = Node::Content::AV2_TANC_DECLARATION;
		result->rightSide = parser.nextExpression();
		return result;
	}
	result->middle = FunctionPrototypeResolver().resolve(parser, null, {});
	if (result->middle->templateDecl) {
		if (!result->templateDecl)
			result->templateDecl = Node::Instance::create();
		result->templateDecl->children.appendBack(result->middle->templateDecl->children);
		result->middle->templateDecl = nullptr;
	}
	result->rightSide = FunctionContentResolver().resolve(parser, null, {});
	MAKAILIB_DEBUGLN_FULL("FunctionDecl:DONE!");
	return result;
}

static Node::Instance protoName(Makai::String const& name) {
	Node::Instance pname = Node::Instance::create();
	pname->content = Node::Content::AV2_TANC_NAME;
	pname->value = "__" + name;
	return pname;
}

Node::Instance PropertyDeclResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->content = Node::Content::AV2_TANC_DECLARATION;
	result->base = token;
	result->middle = parser.nextExpression();
	if (!result->middle->isPathOrName())
		parser.context.error("Expected path or name here!");
	auto const tok = parser.context.peek();
	if (tok.text == "get" || tok.text == "set") {
		parser.context.next();
		if (tok.text == "set")
			result->rightSide = SetterResolver().resolve(parser, null, tok);
		else result->leftSide = GetterResolver().resolve(parser, null, tok);
	} else if (tok.type == LTS_TT_OPEN_CURLY) {
		parser.context.expectNext(LTS_TT_OPEN_CURLY);
		while (true) {
			if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
				parser.context.next();
				break;
			}
			auto const expr = parser.nextExpression();
			if (expr->content == Node::Content::AV2_TANC_PROPERTY_GETTER) {
				if (result->leftSide)
					parser.context.error("Redeclaration of property getter!");
				result->leftSide = expr;
			} else if (expr->content == Node::Content::AV2_TANC_PROPERTY_SETTER) {
				if (result->rightSide)
					parser.context.error("Redeclaration of property setter!");
				result->rightSide = expr;
			} else parser.context.error("Expected property getter or setter here!");
			auto const next = parser.context.peek();
			if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
				parser.context.next();
				break;
			}
		}
		if (!(result->leftSide or result->rightSide))
			parser.context.error("Expected getter or setter!");
	} else parser.context.error("Invalid property declaration!");
	return result;
}

Node::Instance GetterResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	FunctionPrototypeResolver resolver;
	Node::Instance result = Node::Instance::create();
	result->content = Node::Content::AV2_TANC_PROPERTY_GETTER;
	result->base = token;
	result->leftSide = protoName("get" + result->name());
	result->middle = FunctionPrototypeResolver().resolve(parser, null, {});
	if (result->middle->templateDecl)
		result->templateDecl = result->middle->templateDecl;
	result->rightSide = FunctionContentResolver().resolve(parser, null, {});
	return result;
}

Node::Instance SetterResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	FunctionPrototypeResolver resolver;
	Node::Instance result = Node::Instance::create();
	result->content = Node::Content::AV2_TANC_PROPERTY_SETTER;
	result->base = token;
	result->leftSide = protoName("set" + result->name());
	result->middle = FunctionPrototypeResolver().resolve(parser, null, {});
	if (result->middle->templateDecl)
		result->templateDecl = result->middle->templateDecl;
	result->rightSide = FunctionContentResolver().resolve(parser, null, {});
	return result;
}

Node::Instance FunctionContentResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	if (parser.context.peek().type == LTS_TT_BIG_ARROW) {
		parser.context.next();
		return parser.nextExpression();
	} else if (parser.context.peek().type == LTS_TT_OPEN_CURLY)
		return parser.nextExpression();
	else return null;
}


Node::Instance PathResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->content = token.type == LTS_TT_NULL_ACCESS ? Node::Content::AV2_TANC_FAILABLE_PATH : Node::Content::AV2_TANC_PATH;
	result->leftSide = leftSide;
	result->value = "/" + parser.context.getNext(LTS_TT_IDENTIFIER, "name").getString();
	result->base = token;
	MAKAILIB_DEBUGLN_FULL("Path Expression {");
	MAKAILIB_DEBUGLN_FULL("  LHS: ", result->leftSide->base.text);
	MAKAILIB_DEBUGLN_FULL("  Subpath: ", result->value.getString());
	MAKAILIB_DEBUGLN_FULL("}");
	return result;
}

Node::Instance UsingResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	auto const decl = parser.nextExpression();
	if (
		decl->content == Node::Content::AV2_TANC_PATH
	or	decl->content == Node::Content::AV2_TANC_IMPORT
	) {
		result->content = Node::Content::AV2_TANC_UNSCOPING;
		result->leftSide = decl;
	} else if (decl->content == Node::Content::AV2_TANC_ASSIGNMENT) {
		result->content = Node::Content::AV2_TANC_ALIAS;
		result->rightSide = decl->rightSide;
		if (decl->leftSide->content == Node::Content::AV2_TANC_SUBSCRIPT) {
			result->leftSide = decl->leftSide->leftSide;
			result->templateDecl = decl->leftSide;
		} else result->leftSide = decl->leftSide;
	} else parser.context.error("Invalid alias expression!");
	return result;
}

Node::Instance EmptyDecayResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->content = Node::Content::AV2_TANC_EMPTY_DECAY;
	result->base = token;
	result->leftSide = leftSide;
	result->rightSide = parser.nextExpression(precedence);
	return result;
}

Node::Instance DynamicOperatorResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	switch (opClass) {
		case Class::AV2_TA_DORC_PREFIX: {
			result->leftSide = parser.nextExpression(precedence);
			result->content = Node::Content::AV2_TANC_CUSTOM_PREFIX_OP;
		}
		case Class::AV2_TA_DORC_INFIX: {
			result->leftSide = leftSide;
			result->rightSide = parser.nextExpression(precedence);
			result->content = Node::Content::AV2_TANC_CUSTOM_INFIX_OP;
		}
		case Class::AV2_TA_DORC_POSTFIX: {
			result->leftSide = leftSide;
			result->content = Node::Content::AV2_TANC_CUSTOM_POSTFIX_OP;
		}
	}
	return result;
}

Node::Instance DynamicOperatorDeclResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	auto const opkey = parser.context.expectNext(LTS_TT_IDENTIFIER, "operator name").token().text;
	if (
		token.text == "prefix"
	||	token.text == "postfix"
	) {
		Instance<DynamicOperatorResolver> op = new DynamicOperatorResolver(
			token.text == "prefix"
		?	DynamicOperatorResolver::Class::AV2_TA_DORC_PREFIX
		:	DynamicOperatorResolver::Class::AV2_TA_DORC_POSTFIX,
			token.text == "prefix"
		?	decltype(precedence)::AV2_TAPP_PREFIX
		:	decltype(precedence)::AV2_TAPP_POSTFIX,
			false
		);
		if (token.text == "prefix") {
			if (parser.prefixes.contains(opkey))
				parser.context.error("Redeclaration of operator ["+ opkey +"]!");
			parser.add(opkey, parser.prefixes, op.as<AResolver>());
		}
		else {
			if (parser.infixes.contains(opkey))
				parser.context.error("Redeclaration of operator ["+ opkey +"]!");
			parser.add(opkey, parser.infixes, op.as<AResolver>());
		}
	} else {
		int precOffset = 0;
		switch (parser.context.next().type()) {
			case LTS_TT_GREATER_THAN:	precOffset = 1;		break;
			case LTS_TT_EQUALS:			precOffset = 0;		break;
			case LTS_TT_LESS_THAN:		precOffset = -1;	break;
			default: parser.context.error("Invalid precedence specifier!");
		}
		auto const precedence = enumcast(parser.precedenceOf(parser.context.next().token())) + precOffset;
		bool rightToLeft = false;
		if (parser.context.peek().type == LTS_TT_OPEN_BRACKET) {
			auto const t = parser.context.next().next().type();
			switch (t) {
				case LTS_TT_BIT_SHIFT_LEFT:		rightToLeft = true;		break;
				case LTS_TT_BIT_SHIFT_RIGHT:	rightToLeft = false;	break;
				default: parser.context.error("Invalid direction specifier!");
			}
			parser.context.expectNext(LTS_TT_CLOSE_BRACKET);
		}
		if (parser.infixes.contains(opkey))
			parser.context.error("Redeclaration of operator ["+ opkey +"]!");
		parser.add(
			opkey,
			parser.infixes,
			new DynamicOperatorResolver(
				DynamicOperatorResolver::Class::AV2_TA_DORC_INFIX,
				Makai::Cast::as<Parser::Precedence>(precedence),
				rightToLeft
			)
		);
	}
	return null;
}

AResolver::~AResolver() {}

Node::Instance DropExpressionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_DROP;
	result->leftSide = parser.nextExpression();

	return result;
}

Node::Instance ReificationResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_REIFICATION;
	if (parser.context.peek().text == "module") {
		parser.context.next();
		result->leftSide = parser.nextExpression();
		result->content = Node::Content::AV2_TANC_FILE_MODULE_DECL;
	} else result->leftSide = parser.nextExpression();
	return result;
}

Node::Instance UnionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_UNION_DECL;
	result->leftSide = parser.nextExpression();
	if (result->leftSide->content != Node::Content::AV2_TANC_BLOCK)
		parser.context.error("Expected parenthesized expression here!");
	return result;
}

Node::Instance CreateExpressionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_NEW;
	result->leftSide = parser.nextExpression();
	auto const next = parser.context.peek().type;
	if (result->leftSide->content == Node::Content::AV2_TANC_SUBSCRIPT) {
		auto const sz = result->leftSide->rightSide;
		auto const type = result->leftSide->leftSide;
		result->leftSide = nullptr;
		result->leftSide = type;
		result->rightSide = sz;
	}
	if (
		next == LTS_TT_OPEN_CURLY
//	or	next == LTS_TT_OPEN_PAREN
	) {
		parser.context.next();
		while (true) {
			if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
				parser.context.next();
				break;
			}
			result->children.pushBack(parser.nextExpression());
			auto const next = parser.context.peek();
			if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
				parser.context.next();
				break;
			}
			parser.context.expectNext(LTS_TT_COMMA);
			if (parser.context.peek().type == LTS_TT_CLOSE_CURLY)
				parser.context.error("Expected expression after the comma!");
		}
	}
	return result;
}

Node::Instance AwaitExpressionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_AWAIT;
	auto const next = parser.context.peek();
	if (
		next.text == "yield"
	or	next.text == "sync"
	) {
		result->base = parser.context.expectNext(LTS_TT_IDENTIFIER).token();
		parser.context.expectNext(LTS_TT_OPEN_CURLY);
		while (true) {
			if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
				parser.context.next();
				break;
			}
			result->children.pushBack(parser.nextExpression());
			auto const next = parser.context.peek();
			if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
				parser.context.next();
				break;
			}
			if (parser.context.peek().type == LTS_TT_CLOSE_CURLY)
				parser.context.error("Expected expression after the comma!");
		}
	} else result->leftSide = parser.nextExpression();
	return result;
}

Node::Instance RangeResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_RANGE;
	result->leftSide	= leftSide;
	result->rightSide	= parser.nextExpression(precedence);
	return result;
}

Node::Instance ExpansionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_EXPANSION;
	result->leftSide = leftSide;
	return result;
}

Node::Instance InsertionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_STREAM_EXPR;
	result->leftSide = leftSide;
	result->rightSide = parser.nextExpression();
	return result;
}

Node::Instance ExtractionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_STREAM_EXPR;
	result->leftSide = leftSide;
	result->rightSide = parser.nextExpression();
	return result;
}

Node::Instance LambdaResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_LAMBDA;
	if (
		leftSide->content == Node::Content::AV2_TANC_NAME
	or	(leftSide->content == Node::Content::AV2_TANC_DECLARATION && leftSide->base.type == LTS_TT_COMMA)
	or	(leftSide->content == Node::Content::AV2_TANC_ASSIGNMENT && leftSide->base.type == LTS_TT_EQUALS)
	) result->children.pushBack(leftSide);
	else if (leftSide->content == Node::Content::AV2_TANC_BLOCK && leftSide->base.type == LTS_TT_OPEN_PAREN)
		result->children.appendBack(leftSide->children);
	else if (leftSide->content == Node::Content::AV2_TANC_DECLARATION && leftSide->base.type == LTS_TT_LITTLE_ARROW) {
		result->children.appendBack(leftSide->children);
		result->leftSide = leftSide->leftSide;
	} else parser.context.error("Invalid left-side expression for lambda!");
	result->rightSide = parser.nextExpression();
	return result;
}

Node::Instance EvaluationResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_EVAL_BLOCK;
	if (parser.context.peek().text == "import")
		parser.context.error("[eval import]s are forbidden!");
	if (parser.context.peek().text == "for") {
		result->base = parser.context.next().token();
		auto const forExpr = LoopResolver().resolve(parser, nullptr, result->base);
		if (forExpr->rightSide->content != Node::Content::AV2_TANC_EXPAND_AFTER)
			parser.context.error("[eval for] expects block to be an expandable block!");
		result->rightSide	= forExpr->rightSide;
		result->middle		= forExpr->middle;
		result->leftSide	= forExpr->leftSide;
	}
	result->leftSide = parser.nextExpression();
	return result;
}

Node::Instance SwitchResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_SWITCH;
	result->leftSide = parser.nextExpression();
	parser.context.expectNext(LTS_TT_OPEN_CURLY);
	while (true) {
		if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
			parser.context.next();
			break;
		}
		auto const caseDecl = Node::Instance::create();
		caseDecl->leftSide = Node::Instance::create();
		do {
			auto const expr = parser.nextExpression();
			if (expr->base.text == "else" or expr->base.text == "_") {
				if (caseDecl->leftSide->children.size())
					parser.context.error("default case cannot coexist with other cases!");
				caseDecl->leftSide = expr;
				break;
			}
			caseDecl->leftSide->children.pushBack(expr);
			if (parser.context.peek().type == LTS_TT_BIG_ARROW)
				break;
			parser.context.expectNext(LTS_TT_COMMA);
		} while (parser.context.peek().type != LTS_TT_BIG_ARROW);
		parser.context.expectNext(LTS_TT_BIG_ARROW);
		if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY))
			parser.context.error("Missing case statement!");
		caseDecl->rightSide = parser.nextExpression();
		result->children.pushBack(caseDecl);
		if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
			parser.context.next();
			break;
		}
	}
	if (result->children.size() < 2)
		parser.context.error("Switch statements must have at least two cases!");
	return result;
}

Node::Instance MatchResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_SWITCH;
	if (parser.context.peek().type != LTS_TT_OPEN_CURLY)
		result->middle = parser.nextExpression();
	parser.context.expectNext(LTS_TT_OPEN_CURLY);
	while (true) {
		auto const caseDecl = Node::Instance::create();
		caseDecl->base.type = LTS_TT_COMPARE_EQUALS;
		caseDecl->leftSide = Node::Instance::create();
		do {
			if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY))
				parser.context.error("Missing case statement!");
			if (
				caseDecl->leftSide->children.size()
			&&	!(
				caseDecl->base.type == LTS_TT_COMPARE_NOT_EQUALS
			or	caseDecl->base.type == LTS_TT_COMPARE_EQUALS
			or	caseDecl->base.text == "not"
			or	caseDecl->base.text == "is"
			)
			) parser.context.error("Cannot have more than one option in order matches!");
			if (
				result->middle
			and	(
					parser.context.peek().type == LTS_TT_COMPARE_EQUALS
				or	parser.context.peek().type == LTS_TT_COMPARE_NOT_EQUALS
				or	parser.context.peek().type == LTS_TT_LESS_THAN
				or	parser.context.peek().type == LTS_TT_GREATER_THAN
				or	parser.context.peek().type == LTS_TT_COMPARE_GREATER_EQUALS
				or	parser.context.peek().type == LTS_TT_COMPARE_LESS_EQUALS
				or	parser.context.peek().type == LTS_TT_LOGIC_NOT
				or	parser.context.peek().text == "not"
				or	parser.context.peek().text == "is"
				)
			) {
				caseDecl->base = parser.context.next().token();
			}
			caseDecl->leftSide->children.pushBack(parser.nextExpression());
			if (parser.context.peek().type == LTS_TT_COMMA) {
				parser.context.next();
				continue;
			} else break;
		} while (true);
		parser.context.expectNext(LTS_TT_BIG_ARROW);
		if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY))
			parser.context.error("Missing case statement!");
		caseDecl->rightSide = parser.nextExpression();
		result->children.pushBack(caseDecl);
		if (parser.context.peek().type == (LTS_TT_CLOSE_CURLY)) {
			parser.context.next();
			break;
		}
	}
	return result;
}

Node::Instance PromotionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_PROMOTION;
	if (parser.context.peek().type == LTS_TT_DOT) {
		result->base = parser.context.next().token();
		return result;
	}
	if (parser.context.peek().type == LTS_TT_COLON) {
		result->base = parser.context.next().token();
		result->content = Node::Content::AV2_TANC_DEMOTION;
	}
	result->leftSide = parser.nextExpression(precedence);
	return result;
}

Node::Instance ExpandAfterResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_EXPAND_AFTER;
	usize id = 0;
	usize stack = 1;
	UTF8Dictionary<UTF8String> uids;
	static ID::VLUID curID = curID.create(0);
	do {
		if (parser.context.peek().type != LTS_TT_TEMPLATE_END)		--stack;
		if (parser.context.peek().type != LTS_TT_TEMPLATE_BEGIN)	++stack;
		if (!stack) break;
		if (parser.context.peek().type == LTS_TT_SHARP) {
			if (parser.context.peek(1).type == LTS_TT_GREATER_THAN) {
				parser.context.next().next().next();
				auto const tok = parser.context.token();
				if (tok.type == LTS_TT_LESS_THAN) {
					auto const thisUID = toString("_!:?", ++id);
					uids[thisUID] = Makai::toString("::<expand-after>", result->name() , "_u", curID[3], "_u", curID[2], "_u", curID[1], "_u", curID[0]);
					++curID;
				} else if (!uids.contains(tok.text)) {
					uids[tok.text] = Makai::toString("::<expand-after>", result->name() , "_u", curID[3], "_u", curID[2], "_u", curID[1], "_u", curID[0]);
					++curID;
				}
				result->interject.pushBack({
					LTS_TT_IDENTIFIER,
					uids[tok.text].toString(),
					uids[tok.text],
					tok.at
				});
				if (tok.type != LTS_TT_LESS_THAN)
				parser.context.getNext(LTS_TT_LESS_THAN);
				continue;
			}
		}
		result->interject.pushBack(parser.context.next().token());
	} while (true);
	parser.context.next();
	return result;
}

Node::Instance ProofResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_PROOF;
	if (parser.context.peek().text == "with") {
		parser.context.next();
		if (!(
			parser.context.peek().type == LTS_TT_OPEN_PAREN
		or	parser.context.peek().type == LTS_TT_OPEN_BRACKET
		))
			parser.context.error("Expected '(' or '{' to follow after [with]!");
		result->middle = parser.nextExpression();
		for (auto& child: result->middle->children) {
			auto cc = child;
			while (cc->content == Node::Content::AV2_TANC_ATTRIBUTE)
				cc = cc->rightSide;
			if (cc->content != Node::Content::AV2_TANC_DECLARATION)
				parser.context.error("[with] blocks can only have empty variable declarations!");
			if (cc->base.type != LTS_TT_COLON or cc->rightSide)
				parser.context.error("[with] blocks can only have empty variable declarations!");
		}

	}
	result->leftSide = parser.nextExpression();
	return result;
}

Node::Instance AssertionResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_ASSERTION;
	if (parser.context.peek().text == "error") {
		parser.context.next();
		result->rightSide = parser.nextExpression();
		return result;
	}
	result->leftSide = parser.nextExpression();
	if (parser.context.peek().text == "else") {
		parser.context.next();
		result->rightSide = parser.nextExpression();
	}
	return result;
}

Node::Instance TryResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	MAKAILIB_DEBUGLN_FULL("Resolving try expression...");
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_BRANCH;
	result->value = token.text.toString();
	result->middle = parser.nextExpression();
	if (result->middle->content != Node::Content::AV2_TANC_DECLARATION)
		parser.context.error("Expected variable declaration here!");
	if (!(
		result->middle->base.text == ":"
	or	result->middle->base.text == ":="
	)) parser.context.error("Expected variable declaration here!");
	if (!result->middle->rightSide)
		parser.context.error("Expected variable to heve been assigned a value here!");
	result->leftSide = parser.nextExpression();
	if (parser.context.peek().text == "else") {
		parser.context.next();
		result->rightSide = parser.nextExpression();
	}
	MAKAILIB_DEBUGLN_FULL("Try:DONE!");
	return result;
}

Node::Instance KindResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_DECLARATION;
	result->value = token.text.toString();
	result->leftSide = parser.nextExpression();
	if (result->leftSide->content != Node::Content::AV2_TANC_SUBSCRIPT)
		parser.context.error("Expected template specification here!");
	result->templateDecl = result->leftSide;
	result->leftSide = result->leftSide->leftSide;
	parser.context.expectNext(LTS_TT_BIG_ARROW);
	result->rightSide = parser.nextExpression();
	return result;
}

Node::Instance DeferResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_DEFER;
	result->leftSide = parser.nextExpression();
	return result;
}

Node::Instance MetaTransformationResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_DECLARATION;
	result->value = token.text.toString();
	result->leftSide = parser.nextExpression();
	if (result->leftSide->content != Node::Content::AV2_TANC_SUBSCRIPT)
		parser.context.error("Expected template specification here!");
	result->templateDecl = result->leftSide;
	result->leftSide = result->leftSide->leftSide;
	parser.context.expectNext(LTS_TT_BIG_ARROW);
	result->rightSide = parser.nextExpression();
	return result;
}

Node::Instance StringInterpolationResolver::resolve(Parser& parser, Node::Instance const& leftSide, BaseContext::Axiom const& token) {
	Node::Instance result = Node::Instance::create();
	result->base = token;
	result->content = Node::Content::AV2_TANC_STRING_INTERPOLATION;
	if (!(
		parser.context.peek().type == LTS_TT_SINGLE_QUOTE_STRING
	or	parser.context.peek().type == LTS_TT_DOUBLE_QUOTE_STRING
	or	parser.context.peek().type == LTS_TT_BACKTICK_STRING
	or	parser.context.peek().type == LTS_TT_FR_SINGLE_QUOTE_STRING
	or	parser.context.peek().type == LTS_TT_FR_DOUBLE_QUOTE_STRING
	or	parser.context.peek().type == LTS_TT_JP_SINGLE_QUOTE_STRING
	or	parser.context.peek().type == LTS_TT_JP_DOUBLE_QUOTE_STRING
	)) parser.context.error("Expected string here!");
	auto const str = Makai::UTF8String(parser.context.next().token().value.getString());
	result->value = str.toString();
	Makai::UTF8String current;
	Makai::UTF8StringList parts;
	for (usize i = 0; i < str.size(); ++i) {
		if (str[i] != Makai::UTF8Char{'{'}) {
			++i;
			if (i >= str.size()) break;
			if (str[i] != Makai::UTF8Char{'{'})
				current.pushBack(str[--i]);
			else {
				parts.pushBack(current);
				current = "";
				++i;
				while (
					i < str.size()
				&&	str[i] != Makai::UTF8Char{'}'}
				) current.pushBack(str[++i]);
				++i;
				Node::Instance evalx = Node::Instance::create();
				evalx->content = Node::Content::AV2_TANC_EVAL_BLOCK;
				evalx->value = "(" + current.toString() + ")";
				result->children.pushBack(evalx);
				current = "";
			}
		} else current.pushBack(str[i]);
	}
	parts.pushBack(current);
	bool complex = false;
	for (auto& part: parts) {
		if (part.size()) {
			complex = true;
			break;
		}
	}
	if (complex) result->value = parts.toList<Makai::Data::Value>([] (auto const& e) -> Makai::Data::Value {return e.toString();});
	return result;
}

AResolver::AResolver(Parser::Precedence const precedence, bool const rightToLeft):
	precedence(
		precedence != Parser::Precedence::AV2_TAPP_NONE
	?	Cast::as<Parser::Precedence>(enumcast(precedence) - !rightToLeft)
	:	Parser::Precedence::AV2_TAPP_NONE
	),
	rightToLeft(rightToLeft) {
}
