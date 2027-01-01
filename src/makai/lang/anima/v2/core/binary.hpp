#ifndef MAKAILIB_ANIMA_V2_CORE_BINARY_H
#define MAKAILIB_ANIMA_V2_CORE_BINARY_H

#include "module.hpp"

namespace Makai::Anima::V2::Core::BinaryFormat {
	using namespace CTL::Ex::BinaryFormat;

	using ByteReader = Reader;
	using ByteWriter = Writer;

	template <class T> using Data = CTL::Ex::BinaryFormat::Data<T>;
	using Text = CTL::Ex::BinaryFormat::Text;

	using VersionInfo = CTL::Ex::BinaryFormat::Version;

	struct [[CTL_PACKED_STRUCT]] Label: Text {
		u64le id	= 0;
	};

	struct [[CTL_PACKED_STRUCT]] Record {
		u64le id	= 0;
	};

	template <class T>
	requires (sizeof(T) == sizeof(uint64))
	struct [[CTL_PACKED_STRUCT]] Symbol: Record {
		Text	name;
		u64le	hash	= 0;
		T		flags	= T();
		Text	meta;
	};

	struct [[CTL_PACKED_STRUCT]] Mapping {
		u64le src	= 0;
		u64le dst	= 0;
	};

	struct [[CTL_PACKED_STRUCT]] Method: Symbol<Core::MethodFlags> {
		u64le		returnType	= -1;
		Data<u64le>	argTypes;
		u64le		entry		= 0;
		u64le		size		= 0;
	};

	struct [[CTL_PACKED_STRUCT]] Decl: Symbol<Core::TypeFlags> {
		BasicType	basic		= BasicType::AV2_BT_NOT_A_BASIC_TYPE;
		u64le		base		= -1;
		u64le		byteSize	= 0;
		u64le		alignment	= 0;
		Data<u64le>	fields;
	};

	struct [[CTL_PACKED_STRUCT]] Module {
		HeaderTable<Decl>	types;
		HeaderTable<Method>	methods;
	};

	struct [[CTL_PACKED_STRUCT]] Include {
		u64le				module	= 0;
		HeaderTable<Record>	types;
		HeaderTable<Record>	methods;
	};

	struct [[CTL_PACKED_STRUCT]] External {
		HeaderTable<Include> modules;
	};

	struct [[CTL_PACKED_STRUCT]] Shared {
		StringTable<String> libraries;
		StringTable<String> modules;
		StringTable<String> interops;
	};

	struct [[CTL_PACKED_STRUCT]] ANI {
		HeaderTable<Label>	in;
		StringTable<String>	out;
		Header<Shared>		shared;
	};

	struct [[CTL_PACKED_STRUCT]] FileStructure {
		As<char const[10]>	magic = "AV2::ANPB";
		Core::Module::Type	type;
		VersionInfo			artVersion		= {1, 0, 0, 0, 0};
		VersionInfo			binVersion		= {1, 0, 0, 0, 0};
		VersionInfo			moduleVersion	= {1, 0, 0, 0, 0};
		u64le				flags			= 0;
		u64le				moduleFlags		= 0;
		u64le				entry			= 0;
		u64le				totalTypes		= 0;
		u64le				totalMethods	= 0;
		StringTable<String>	strings;
		ByteBlockTable		byteValues;
		Data<u64le>			jumps;
		Data<Instruction>	code;
		Data<u64le>			relocations;
		Header<ANI>			ani;
		Header<Module>		module;
		Header<External>	external;

		bool has(u64 const bit) const {
			return flags & bit;
		}
	};

	using FileHeader = Header<FileStructure>;

	struct Error {
		String message;
	};

	using Builder = Encoder<FileStructure>;

	Result<Core::Module, Error>	fromBytes(Bytes<> const& source);
	Result<Bytes<>, Error>		toBytes(Core::Module const& source, bool const strip = false);
}

#endif
