#ifndef MAKAILIB_ANIMA_V2_TOOLCHAIN_COMPILER_BREVE_INTERMEDIATE_H
#define MAKAILIB_ANIMA_V2_TOOLCHAIN_COMPILER_BREVE_INTERMEDIATE_H

#include "../../assembler/assembler.hpp"
#include "../../../core/core.hpp"
#include "node.hpp"

namespace Makai::Anima::V2::Toolchain::Compiler::Breve {
	// TODO: Breve Intermediate Representation Binary (.birb) file format

	struct Intermediate;

	struct Labeled: ID::Identifiable<ID::VLUID const> {
		UTF8String	name;
		UTF8String	pureName;
		u64			hash;

		constexpr String idName() const {
			auto const base = id();
			return toString("_ID_u", base[3], "u", base[2], "u", base[1], "u", base[0], "_");
		}

		inline UTF8String safeNameForIdentifiers() const {
			return "__Breve_" + Regex::replace(name.toString(), "\\W", "_X_");
		}

		inline UTF8String entryLabel() const	{return safeNameForIdentifiers() + "_start" + idName();	}
		inline UTF8String exitLabel() const		{return safeNameForIdentifiers() + "_end" + idName();	}

		Labeled(UTF8String const& name): name(name) {}
	};

	struct Positioned {
		Instance<Node> node;
	};

	enum class ExecutionContext: byte {
		AV2_TCB_EC_NONE,
		AV2_TCB_EC_RUNTIME,
		AV2_TCB_EC_MIXED,
		AV2_TCB_EC_COMPILE,
	};

	enum class Visibility: byte {
		AV2_TCBV_PUBLIC,
		AV2_TCBV_PROTECTED,
		AV2_TCBV_PRIVATE,
	};

	struct Visible {
		Visibility visibility = Visibility::AV2_TCBV_PUBLIC;

		constexpr bool isPublic() const		{return visibility <= Visibility::AV2_TCBV_PUBLIC;		}
		constexpr bool isProtected() const	{return visibility <= Visibility::AV2_TCBV_PROTECTED;	}
		constexpr bool isPrivate() const	{return visibility <= Visibility::AV2_TCBV_PRIVATE;		}

		constexpr void makePublic()		{visibility = Visibility::AV2_TCBV_PUBLIC;		}
		constexpr void makeProtected()	{visibility = Visibility::AV2_TCBV_PROTECTED;	}
		constexpr void makePrivate()	{visibility = Visibility::AV2_TCBV_PRIVATE;		}
	};

	struct Namespace;
	struct TypeDecl;
	struct Function;
	struct Variable;
	struct Attribute;
	struct Trait;
	struct Property;
	struct Overload;

	struct Implementation;

	struct IComposable {
		virtual ~IComposable() {}
		virtual Instance<Implementation> compose() const = 0;
	};

	struct IWritable {
		virtual ~IWritable();

		virtual void addPreLine(UTF8String const& what) = 0;
		virtual void addMainLine(UTF8String const& what) = 0;
		virtual void addPostLine(UTF8String const& what) = 0;

		template <class... Types>
		void writePreLine(Types const&... values) {
			addPreLine((... + (" " + toString(values))));
		}

		template <class... Types>
		void writeMainLine(Types const&... values) {
			addMainLine((... + (" " + toString(values))));
		}

		template <class... Types>
		void writePostLine(Types const&... values) {
			addPostLine((... + (" " + toString(values))));
		}

	private:
		template <class T>
		constexpr static UTF8String toString(T const& value) {
			if constexpr (Makai::Type::OneOf<T, UTF8String, UTF32String, String>)
				return value;
			else return Makai::toString(value);
		}
	};

	struct Scoped {
		Handle<Namespace> scope;
	};

	struct ISerializable {
		virtual ~ISerializable() {}
		virtual Makai::Data::Value serialize() const = 0;
	};

	struct Implementation: IWritable, IComposable, ISerializable {
		using Instance		= Instance<Implementation>;
		UTF8StringList pre, main, post;

		void addPreLine(UTF8String const& what) override;
		void addMainLine(UTF8String const& what) override;
		void addPostLine(UTF8String const& what) override;

		Instance compose() const override {
			auto const impl = new Implementation;
			impl->pre = pre;
			impl->main = main;
			impl->post = post;
			return impl;
		}

		UTF8String toString() const {return pre.join("\n") + "\n" + main.join("\n") + "\n" + post.join("\n");}

		Makai::Data::Value serialize() const override;

		Implementation() {}
		virtual ~Implementation() {}
	};

	struct Metadata {
		using Instance = Instance<Metadata>;

		Makai::Instance<Attribute>	attribute;
		Makai::Data::Value			value;
	};

	struct Reifiable {
		using TemplateArgument = Union<Instance<Namespace>, Data::Value>;

		Instance<Node>				declaration;
		List<Instance<Namespace>>	state;
	};

	struct Namespace: Labeled, Positioned, IComposable, Visible, ISerializable, Reifiable {
		using TypeRef		= Instance<TypeDecl>;
		using FunctionRef	= Instance<Function>;
		using VariableRef	= Instance<Variable>;
		using AttributeRef	= Instance<Attribute>;
		using TraitRef		= Instance<Trait>;
		using PropertyRef	= Instance<Property>;
		using OverloadRef	= Instance<Overload>;

		using Instance		= Instance<Namespace>;

		usize varc = 0;

		UTF8Dictionary<Instance> subspaces;

		UTF8Dictionary<Metadata::Instance> meta;

		bool declaredAsNamespace = false;

		TypeRef			type;
		FunctionRef		function;
		VariableRef		variable;
		AttributeRef	attribute;
		TraitRef		trait;
		PropertyRef		property;

		bool implementContents = false;

		Implementation::Instance	impl = impl.create();

		Instance resolve(UTF8StringList const& path) const;

		Namespace(UTF8String const& name = "");
		virtual ~Namespace();

		bool isPureNamespace() const;

		Implementation::Instance compose() const override;

		Makai::Data::Value serialize() const override;

		UTF8String metaID() const;

		String const dtx;

		List<Node::Instance> deferred;
	};

	struct TypeDecl: Labeled, Positioned, Scoped, ISerializable, Reifiable {
		enum class Definition {
			AV2_TCTD_BASIC,
			AV2_TCTD_ARRAY,
			AV2_TCTD_STRUCT,
			AV2_TCTD_ENUM,
			AV2_TCTD_TEMPLATE,
		};

		Core::TypeFlags							flags = {};
		Definition								def;
		Nullable<Core::BasicType>				basic;
		Namespace::TypeRef						base;
		Nullable<UTF8String>					artEquivalent;
		UTF8Dictionary<Namespace::VariableRef>	fields;
		UTF8Dictionary<Namespace::FunctionRef>	methods;
		List<Namespace::OverloadRef>			constructors;
		UTF8Dictionary<Namespace::OverloadRef>	operators;
		List<Namespace::TypeRef>				args;
		UTF8Dictionary<Namespace::TraitRef>		traits;

		Nullable<u64> byteSize;

		String const dtx;

		usize uses = 0;

		bool explicitNew = false;

		static Namespace::TypeRef stronger(Namespace::TypeRef const& a, Namespace::TypeRef const& b);

		bool derivedFrom(Namespace::TypeRef const& otherType) const;

		Makai::Data::Value serialize() const override;

		String basicNumberName() const {
			if (!basic) return "";
			switch (*basic) {
				case Core::BasicType::AV2_BT_INT8:		return ("i8");
				case Core::BasicType::AV2_BT_INT16:		return ("i16");
				case Core::BasicType::AV2_BT_INT32:		return ("i32");
				case Core::BasicType::AV2_BT_INT64:		return ("i64");
				case Core::BasicType::AV2_BT_UINT8:		return ("u8");
				case Core::BasicType::AV2_BT_UINT16:	return ("u16");
				case Core::BasicType::AV2_BT_UINT32:	return ("u32");
				case Core::BasicType::AV2_BT_UINT64:	return ("u64");
				case Core::BasicType::AV2_BT_REAL32:	return ("f32");
				case Core::BasicType::AV2_BT_REAL64:	return ("f64");
				case Core::BasicType::AV2_BT_REAL128:	return ("f128");
				default: return "";
			}
		}

		UTF8String metaID() const;

		TypeDecl(UTF8String const& name = "");
		virtual ~TypeDecl();
	};

	struct Overload: Scoped, ISerializable {
		struct BuiltIn {
			struct CallError {
				enum class Kind {
					AV2_TCB_FO_BICEK_NO_BUILTIN,
					AV2_TCB_FO_BICEK_INVALID_ARG,
				};
				Kind		kind;
				Data::Value	info;
			};

			struct Return {
				Namespace::TypeRef	type;
				Data::Value			value;
			};

			using Result = Makai::Result<Return, CallError>;
			using Call = Makai::Function<Result(Data::Value::ArrayType const&)>;

			Call call = noCall();

			static Call noCall() {
				return [] (auto const&) {
					return CallError{
						CallError::Kind::AV2_TCB_FO_BICEK_NO_BUILTIN
					};
				};
			}
		};

		struct Variant {
			enum class External {
				AV2_TCB_FO_VE_NONE,
				AV2_TCB_FO_VE_ART_CALL,
				AV2_TCB_FO_VE_DYNLIB,
				AV2_TCB_FO_VE_FFI,
			};
			enum class Object {
				AV2_TCB_FO_VO_NONE,
				AV2_TCB_FO_VO_GLOBAL,
				AV2_TCB_FO_VO_CLASS,
				AV2_TCB_FO_VO_INSTANCE,
			};

			External			external	= External::AV2_TCB_FO_VE_NONE;
			Object				object		= Object::AV2_TCB_FO_VO_NONE;
			ExecutionContext	context		= ExecutionContext::AV2_TCB_EC_NONE;

			constexpr bool operator==(External const variant) const			{return variant == external;	}
			constexpr bool operator==(Object const variant) const			{return variant == object;		}
			constexpr bool operator==(ExecutionContext const variant) const	{return variant == context;		}

			constexpr Variant& operator=(External const variant)		{return (external = variant, *this);	}
			constexpr Variant operator=(Object const variant)			{return (object = variant, *this);		}
			constexpr Variant operator=(ExecutionContext const variant)	{return (context = variant, *this);		}
		};
		Namespace::TypeRef				result;
		List<Namespace::VariableRef>	arguments;
		UTF8String						entry;
		UTF8String						outEntry;
		UTF8String						sigEntry;
		UTF8String						dynlib;
		Handle<TypeDecl>				methodOf;
		Variant							variant;
		bool							optional = false;
		bool							hasImplementation = false;
		bool							staticEntity = false;
		bool							variadic = false;
		bool							constructor = false;
		UTF8String						operatorFor = "";
		Handle<Overload>				fullImpl;
		Node::Instance					proto = nullptr;
		Node::Instance					decl = nullptr;
		Nullable<BuiltIn>				builtin;

		usize uses = 0;

		UTF8Dictionary<Metadata::Instance> meta;

		UTF8String prototype() const;

		Makai::Data::Value serialize() const override;

		Overload();
		virtual ~Overload();
	};

	struct Function: Labeled, Positioned, ISerializable, Reifiable {
		using Overload = Overload;

		using OverloadRef = Namespace::OverloadRef;

		List<OverloadRef> overloads;
		List<OverloadRef> current;

		OverloadRef sigCall;

		bool generic = false;

		using ArgTypes = List<Namespace::TypeRef>;

		enum class FuzzySearch {
			AV2_TCF_FS_NONE,
			AV2_TCF_FS_ALL_ARGS,
			AV2_TCF_FS_ALL_EXCEPT_FIRST,
		};

		struct SearchResult {
			OverloadRef	match;
			bool		exact;

			constexpr operator bool() const {return match;};
		};

		SearchResult overloadFromVariables(List<Namespace::VariableRef> const& args, FuzzySearch const fuzz = FuzzySearch::AV2_TCF_FS_NONE) const;
		SearchResult overloadFromTypes(ArgTypes const& args, FuzzySearch const fuzz = FuzzySearch::AV2_TCF_FS_NONE) const;

		Makai::Data::Value serialize() const override;

		Function(UTF8String const& name = "");
		virtual ~Function();
	};

	struct Variable: Labeled, Positioned, Scoped, ISerializable, Reifiable {
		Handle<TypeDecl>	type;
		Namespace::Instance	initializer;
		UTF8String			source;
		Data::Value			value;
		bool				defaulted = false;
		bool				global = false;
		bool				staticEntity = false;
		Handle<TypeDecl>	fieldOf;
		uint64				id = 0;
		Handle<Namespace>	parentScope;
		UTF8String			passBy = "move";
		bool				hasValue = false;
		Node::Instance		lastConsumer;
		bool				isConstant = false;

		struct FFIRemap {
			Makai::FFI::Type::ID	toType;
			bool					isString = false;
			bool					byRef = false;

			static AtomicCell<FFIRemap> from(Namespace::TypeRef const& type);
		};

		AtomicCell<FFIRemap> ffi;

		ExecutionContext	context = ExecutionContext::AV2_TCB_EC_NONE;

		constexpr bool isCompiled() const {
			return context > ExecutionContext::AV2_TCB_EC_RUNTIME;
		}

		constexpr void compile(Data::Value const& dv = Data::Value::undefined()) {
			context = ExecutionContext::AV2_TCB_EC_COMPILE;
			value = dv;
		}

		constexpr bool exists() const {
			return isCompiled() or hasValue;
		}

		constexpr void fill() {
			setFillState(true);
		}

		constexpr void setFillState(bool const flag) {
			hasValue = flag;
		}

		constexpr void fillIf(bool const cond) {
			if (cond) fill();
		}

		constexpr UTF8String consume(Node::Instance const& consumer) {
			if (isConstant) return getSource();
			if (!isCompiled() && passBy == "move")
				hasValue = false;
			lastConsumer = consumer;
			return getSource();
		}

		constexpr UTF8String getSource() {
			if (isCompiled())
				return value.toString() + " " + type->basicNumberName();
			auto const pb = (isConstant ? "copy" : passBy);
			if (global) return pb + " " + source;
			else return pb + " local[" + Makai::toString(id) + "]";
		}

		constexpr String consumerInfo() {
			if (!lastConsumer) {
				return
					"FILE: EOF"
					"\nLINE: none"
					"\nCOLUMN: none"
				;
			} else {
				auto const tok = lastConsumer->base;
				return toString(
					"FILE:", tok.sourceFile,
					"\nLINE:", tok.at.line,
					"\nCOLUMN:", tok.at.column
				);
			}
		}

		constexpr String emptyVarError() {
			return lastConsumer ? varHasBeenConsumedError() : uninitError();
		}

		constexpr String varHasBeenConsumedError() {
			return Makai::toString(
				"Variable has been referenced after value has been moved!",
				"\nValue was consumed here:\n",
				consumerInfo()
			);
		}

		constexpr String uninitError() {
			return Makai::toString("Variable has not yet been initialized here!");
		}

		Makai::Data::Value serialize() const override;

		Variable(UTF8String const& name = "");
		virtual ~Variable();
	};

	struct Attribute: Labeled, Positioned, ISerializable, Reifiable {
		enum class Target: uint64 {
			AV2_TAAT_EMPTY		= 0,
			AV2_TAAT_TYPE		= 1 << 0,
			AV2_TAAT_ATTRIBUTE	= 1 << 1,
			AV2_TAAT_VARIABLE	= 1 << 2,
			AV2_TAAT_FUNCTION	= 1 << 3,
			AV2_TAAT_PROPERTY	= 1 << 4,
			AV2_TAAT_NAMESPACE	= 1 << 5,
			AV2_TAAT_TRAIT		= 1 << 6,
			AV2_TAAT_EVERYTHING	= Makai::Limit::MAX<uint64>
		};

		Target	target		= Target::AV2_TAAT_EVERYTHING;
		usize	useCount	= 0;
		usize	globalMin	= 0;
		usize	globalMax	= -1;

		struct Field {
			Data::Value::Kind	type;
			Data::Value			defaultValue;
			bool				path = false;
		};

		UTF8Dictionary<Field> fields;

		UTF8StringList fieldMap;

		uint64 baseTypeHash = 0;

		Functor<void(Intermediate&, Namespace::Instance const&, Data::Value const&, Attribute&)> transform;

		static bool matchesTarget(Namespace const& ns, Target const target);

		Makai::Data::Value serialize() const override;

		Attribute(UTF8String const& name = "");
		virtual ~Attribute();
	};

	struct Property:  Labeled, Positioned, Scoped, ISerializable, Reifiable {
		Namespace::TypeRef		type;
		Namespace::FunctionRef	getter;
		Namespace::FunctionRef	setter;
		Handle<TypeDecl>		fieldOf;

		Makai::Data::Value serialize() const override;

		Property(UTF8String const& name = "");
		virtual ~Property();
	};

	constexpr Attribute::Target operator&(Attribute::Target const& a, Attribute::Target const& b) {
		return Makai::Cast::as<Attribute::Target>(enumcast(a) & enumcast(b));
	}

	constexpr Attribute::Target operator|(Attribute::Target const& a, Attribute::Target const& b) {
		return Makai::Cast::as<Attribute::Target>(enumcast(a) | enumcast(b));
	}

	constexpr Attribute::Target operator~(Attribute::Target const& a) {
		return Makai::Cast::as<Attribute::Target>(~enumcast(a));
	}

	struct Trait: Labeled, Positioned, Scoped, ISerializable, Reifiable {
		Makai::Data::Value serialize() const override;

		Trait(UTF8String const& name = "");
		virtual ~Trait();
	};


	struct SymbolTable {
		struct Template {
			using Instance = Instance<Template>;

			struct Parameter {
				UTF8String						name;
				Namespace::TypeRef				type;
				List<Namespace::TraitRef>		traits;
				List<Namespace::VariableRef>	constraints;
				Node::Instance					defaultValue;
			};

			using ParameterNames	= UTF8StringList;
			using ParameterMap		= Dictionary<Parameter>;

			UTF8String		name;
			Node::Instance	decl;
			ParameterMap	params;
			ParameterNames	names;
		};

		UTF8Dictionary<Namespace::Instance>					all;
		UTF8Dictionary<Namespace::TypeRef>					types;
		UTF8Dictionary<Namespace::TypeRef>					basics;
		Map<Handle<TypeDecl>, Namespace::TypeRef>			arrays;
		Map<Handle<TypeDecl>, Namespace::TypeRef>			nullables;
		Map<List<Namespace::TypeRef>, Namespace::TypeRef>	tuples;
		Map<List<Namespace::TypeRef>, Namespace::TypeRef>	unions;
		Map<Node::Instance, Template::Instance>				templates;
		UTF8Dictionary<Namespace::Instance>					reifications;
		UTF8Dictionary<Node::Instance>						expandAfter;

		struct GlobalTrait {
			Namespace::TraitRef baseTrait;
			Node::Instance declaration;
			Node::Instance selfConstraint;
		};

		List<GlobalTrait> globalTraits;

		void append(SymbolTable const& other);
	};

	struct File {
		Namespace::Instance		structure;
		SymbolTable				symbols;
	 	Function::OverloadRef	main;
	};

	struct Intermediate: IWritable, ISerializable {
		using Instance = Instance<Intermediate>;

		Namespace::Instance root = root.create();

		List<Handle<Function::Overload>>	before;
		Handle<Function::Overload>			main;
		List<Handle<Function::Overload>>	after;

		void addPreLine(UTF8String const& what) override;
		void addMainLine(UTF8String const& what) override;
		void addPostLine(UTF8String const& what) override;

		List<Namespace::Instance> scopeStack;
		List<Namespace::Instance> loopStack;
		List<Function::OverloadRef> functionStack;

		UTF8Dictionary<UTF8String> stringAliases;
		UTF8Dictionary<UTF8String> byteAliases;

		Namespace::Instance resolve(UTF8StringList const& path) const;
		Namespace::Instance push(UTF8StringList const& path);
		void pop(usize const count);
		Namespace::Instance top();
		Namespace::Instance parent();

		Implementation::Instance impl();

		void addGlobalAttribute(Namespace::AttributeRef const& attrib);

		Intermediate();
		virtual ~Intermediate();

		Makai::Data::Value serialize() const override;

		SymbolTable symbols;

		void append(Intermediate const& other);

		void addSymbol(Namespace::Instance const& sym);

		UTF8String createStringAlias(UTF8String const& name, UTF8String const& str);
		UTF8String createByteAlias(UTF8String const& name, Bytes<> const& bin);

		struct BuiltIn {
			using Args		= Data::Value::ArrayType;
			using Return	= Data::Value;
			using Call		= Makai::Function<Return(Intermediate&, Args const&)>;
			using Functions	= UTF8Dictionary<Call>;

			Functions functions;
		};

		static BuiltIn builtins;

		static bool addBuiltInFunction(UTF8String const& name, BuiltIn::Call const& call);
	};
}

#endif
