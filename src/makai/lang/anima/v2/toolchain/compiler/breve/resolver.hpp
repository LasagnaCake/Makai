#ifndef MAKAILIB_ANIMA_V2_TOOLCHAIN_COMPILER_BREVE_RESOLVER_H
#define MAKAILIB_ANIMA_V2_TOOLCHAIN_COMPILER_BREVE_RESOLVER_H

#include "../../assembler/assembler.hpp"
#include "../../../core/core.hpp"
#include "parser.hpp"

namespace Makai::Anima::V2::Toolchain::Compiler::Breve {
	struct AResolver {
		virtual ~AResolver();

		AResolver(Parser::Precedence const precedence = Parser::Precedence::AV2_TAPP_NONE, bool const rightToLeft = false);

		virtual Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) = 0;

		Parser::Precedence const	precedence;
		bool const					rightToLeft;
	};

	struct EmptyResolver: AResolver {
		EmptyResolver(): AResolver() {}
		virtual ~EmptyResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct ExitResolver: AResolver {
		ExitResolver(): AResolver() {}
		virtual ~ExitResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct DirectResolver: AResolver {
		DirectResolver(): AResolver(Parser::Precedence::AV2_TAPP_NONE) {}
		virtual ~DirectResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct SpecialDirectResolver: AResolver {
		SpecialDirectResolver(): AResolver(Parser::Precedence::AV2_TAPP_NONE) {}
		virtual ~SpecialDirectResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct PathResolver: AResolver {
		PathResolver(): AResolver(Parser::Precedence::AV2_TAPP_PATH, false) {}
		virtual ~PathResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct PrefixResolver: AResolver {
		PrefixResolver(): AResolver(Parser::Precedence::AV2_TAPP_PREFIX, true) {}
		virtual ~PrefixResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct InlineMinimaResolver: AResolver {
		InlineMinimaResolver(): AResolver(Parser::Precedence::AV2_TAPP_PREFIX, true) {}
		virtual ~InlineMinimaResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct InfixResolver: AResolver {
		using AResolver::AResolver;
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct PostfixResolver: AResolver {
		PostfixResolver(): AResolver(Parser::Precedence::AV2_TAPP_POSTFIX, false) {}
		virtual ~PostfixResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct CastResolver: AResolver {
		CastResolver(): AResolver(Parser::Precedence::AV2_TAPP_CAST, false) {}
		virtual ~CastResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct FunctionCallResolver: AResolver {
		FunctionCallResolver(): AResolver(Parser::Precedence::AV2_TAPP_FN_CALL, false) {}
		virtual ~FunctionCallResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct BlockResolver: AResolver {
		BlockResolver(): AResolver(Parser::Precedence::AV2_TAPP_BLOCK, false) {}
		virtual ~BlockResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct SubExpressionResolver: AResolver {
		SubExpressionResolver(): AResolver() {}
		virtual ~SubExpressionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct BranchResolver: AResolver {
		BranchResolver(): AResolver() {}
		virtual ~BranchResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct LoopResolver: AResolver {
		LoopResolver(): AResolver() {}
		virtual ~LoopResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct InlineIfElseResolver: AResolver {
		InlineIfElseResolver(): AResolver(Parser::Precedence::AV2_TAPP_INLINE_CONDITIONAL, false) {}
		virtual ~InlineIfElseResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct AttributeResolver: AResolver {
		AttributeResolver(): AResolver() {}
		virtual ~AttributeResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct AssignmentResolver: AResolver {
		AssignmentResolver(): AResolver(Parser::Precedence::AV2_TAPP_ASSIGN, true) {}
		virtual ~AssignmentResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct FunctionPrototypeResolver: AResolver {
		FunctionPrototypeResolver(): AResolver() {}
		virtual ~FunctionPrototypeResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct FunctionContentResolver: AResolver {
		FunctionContentResolver(): AResolver() {}
		virtual ~FunctionContentResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct FunctionDeclResolver: AResolver {
		FunctionDeclResolver(): AResolver(Parser::Precedence::AV2_TAPP_DECL, false) {}
		virtual ~FunctionDeclResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct VariableDeclResolver: AResolver {
		VariableDeclResolver(): AResolver(Parser::Precedence::AV2_TAPP_DECL, false) {}
		virtual ~VariableDeclResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct ExtensionResolver: AResolver {
		ExtensionResolver(): AResolver() {}
		virtual ~ExtensionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct ArrayResolver: AResolver {
		ArrayResolver(Parser::Precedence const precedence = Parser::Precedence::AV2_TAPP_NONE): AResolver(precedence) {}
		virtual ~ArrayResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct NullableDeclResolver: AResolver {
		NullableDeclResolver(): AResolver(Parser::Precedence::AV2_TAPP_POSTFIX, false) {}
		virtual ~NullableDeclResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct ImportResolver: AResolver {
		ImportResolver(): AResolver() {}
		virtual ~ImportResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct TemplateDeclResolver: AResolver {
		TemplateDeclResolver(): AResolver() {}
		virtual ~TemplateDeclResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct NamedBlockDeclResolver: AResolver {
		bool const optionalName;
		bool const canInherit;
		NamedBlockDeclResolver(bool const optionalName = true, bool const canInherit = false): AResolver(), optionalName(optionalName), canInherit(canInherit) {}
		virtual ~NamedBlockDeclResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct TraitDeclResolver: AResolver {
		TraitDeclResolver(): AResolver() {}
		virtual ~TraitDeclResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct EnumResolver: AResolver {
		EnumResolver(): AResolver() {}
		virtual ~EnumResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct PropertyDeclResolver: AResolver {
		PropertyDeclResolver(): AResolver() {}
		virtual ~PropertyDeclResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct GetterResolver: AResolver {
		GetterResolver(): AResolver() {}
		virtual ~GetterResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct SetterResolver: AResolver {
		SetterResolver(): AResolver() {}
		virtual ~SetterResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct InlineStructureResolver: AResolver {
		InlineStructureResolver(): AResolver() {}
		virtual ~InlineStructureResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct DynamicOperatorDeclResolver: AResolver {
		DynamicOperatorDeclResolver(): AResolver() {}
		virtual ~DynamicOperatorDeclResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct UsingResolver: AResolver {
		UsingResolver(): AResolver() {}
		virtual ~UsingResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct DropExpressionResolver: AResolver {
		DropExpressionResolver(): AResolver() {}
		virtual ~DropExpressionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct CreateExpressionResolver: AResolver {
		CreateExpressionResolver(): AResolver() {}
		virtual ~CreateExpressionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct EmptyDecayResolver: AResolver {
		EmptyDecayResolver(): AResolver(Parser::Precedence::AV2_TAPP_NULL_DECAY, false) {}
		virtual ~EmptyDecayResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct RangeResolver: AResolver {
		RangeResolver(): AResolver(Parser::Precedence::AV2_TAPP_RANGE_EXPR, false) {}
		virtual ~RangeResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct ExpansionResolver: AResolver {
		ExpansionResolver(): AResolver(Parser::Precedence::AV2_TAPP_EXPAND_EXPR, false) {}
		virtual ~ExpansionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct AwaitExpressionResolver: AResolver {
		AwaitExpressionResolver(): AResolver() {}
		virtual ~AwaitExpressionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct InsertionResolver: AResolver {
		InsertionResolver(): AResolver(Parser::Precedence::AV2_TAPP_INSERT_EXTRACT, true) {}
		virtual ~InsertionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct ExtractionResolver: AResolver {
		ExtractionResolver(): AResolver(Parser::Precedence::AV2_TAPP_INSERT_EXTRACT, false) {}
		virtual ~ExtractionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct LambdaResolver: AResolver {
		LambdaResolver(): AResolver(Parser::Precedence::AV2_TAPP_DECL, false) {}
		virtual ~LambdaResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct DynamicOperatorResolver: AResolver {
		enum class Class {
			AV2_TA_DORC_PREFIX,
			AV2_TA_DORC_INFIX,
			AV2_TA_DORC_POSTFIX,
		};
		Class opClass;
		DynamicOperatorResolver(Class const opClass, Parser::Precedence const precedence, bool const rightToLeft): AResolver(precedence, rightToLeft), opClass(opClass) {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct EvaluationResolver: AResolver {
		EvaluationResolver(): AResolver() {}
		virtual ~EvaluationResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct SwitchResolver: AResolver {
		SwitchResolver(): AResolver() {}
		virtual ~SwitchResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct MatchResolver: AResolver {
		MatchResolver(): AResolver() {}
		virtual ~MatchResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct ReificationResolver: AResolver {
		ReificationResolver(): AResolver() {}
		virtual ~ReificationResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct UnionResolver: AResolver {
		UnionResolver(): AResolver() {}
		virtual ~UnionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct AssertionResolver: AResolver {
		AssertionResolver(): AResolver() {}
		virtual ~AssertionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct ProofResolver: AResolver {
		ProofResolver(): AResolver() {}
		virtual ~ProofResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct PromotionResolver: AResolver {
		PromotionResolver(): AResolver(Parser::Precedence::AV2_TAPP_PREFIX, true) {}
		virtual ~PromotionResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct MetaTransformationResolver: AResolver {
		MetaTransformationResolver(): AResolver() {}
		virtual ~MetaTransformationResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct KindResolver: AResolver {
		KindResolver(): AResolver() {}
		virtual ~KindResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct TryResolver: AResolver {
		TryResolver(): AResolver() {}
		virtual ~TryResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct StringInterpolationResolver: AResolver {
		StringInterpolationResolver(): AResolver() {}
		virtual ~StringInterpolationResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct ExpandAfterResolver: AResolver {
		ExpandAfterResolver(): AResolver() {}
		virtual ~ExpandAfterResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};

	struct DeferResolver: AResolver {
		DeferResolver(): AResolver() {}
		virtual ~DeferResolver() {}
		Node::Instance resolve(Parser& parser, Node::Instance const& lhs, BaseContext::Axiom const& token) override;
	};
}

#endif
