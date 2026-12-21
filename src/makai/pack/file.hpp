#ifndef MAKAILIB_PACK_FILE_H
#define MAKAILIB_PACK_FILE_H

#include "core.hpp"

namespace Makai::Pack {
	namespace BF = BinaryFormat;
	using namespace BF;

	/// @brief Hash IV block.
	struct Block: BF::RawBytes {
		/// @brief Creates an IV block with a cryptographically-secure random number generator operation.
		/// @return IV block.
		static Bytes<> createFor(Encryption const method);
	};

	struct [[CTL_PACKED_STRUCT]] PackedEntry {
		struct [[CTL_PACKED_STRUCT]] Mode {
			Compression		compression	= Compression::PC_ZIP;
			Encryption		encryption	= Encryption::PE_GCM_AES256;
			u8				level		= 9;
		};

		u64le			unpacked	= 0;
		u64le			packed		= 0;
		Mode			mode;
		u64le			hash		= 0;
		BF::RawBytes	block;
	};

	struct [[CTL_PACKED_STRUCT]] File: PackedEntry {
		BF::RawBytes contents;

		Nullable<Bytes<>> unpackFrom(BF::IReadable& reader, String const& key) const;
	};

	struct [[CTL_PACKED_STRUCT]] Directory: PackedEntry {
		BF::RawBytes		names;
		HeaderTable<File>	files;
	};

	constexpr BF::Version const FILE_FORMAT_VERSION = {1, 0, 0, 0, 0};

	struct [[CTL_PACKED_STRUCT]] PackInfo {
		/// @brief Size of file token identifier.

		struct FileToken {
			u64le value;

			constexpr static FileToken create() {
				dcstring tok = "Mk::Pack";
				u64 val = 0;
				for (usize i = 0; i < sizeof(tok)-1; ++i)
					val |= Cast::as<u64>(tok[i]) << (i*8);
				return FileToken{.value = toLittleEndian(val)};
			}
		};


		/// @brief File archive header flags.
		struct [[CTL_FLAG_STRUCT(uint64)]] Flags {
			uint64: 0;
		};

		FileToken			token		= FileToken::create();
		BF::Version			version		= FILE_FORMAT_VERSION;
		Flags				flags;
		Header<Directory>	directory;

		constexpr bool valid() const {
			FileToken const vt = FileToken::create();
			return (token.value == vt.value);
		}
	};

	struct Archive {
		struct FileEntry {
			Bytes<>				data;
			PackedEntry::Mode	mode;
		};

		enum class LoadError: u16 {
			PLE_ALREADY_OPEN,
			PLE_FILE_IS_NOT_A_PACK,
			PLE_FILE_IS_TOO_NEW,
			PLE_BROKEN_HEADER,
			PLE_BROKEN_DIR_HEADER,
			PLE_BROKEN_DIR_STRUCTURE,
			PLE_BROKEN_FILE_NAMES,
			PLE_INVALID_FILE_NAMES,
			PLE_NOT_A_PACK,
			PLE_NO_HEADER
		};

		enum class GetError: u16 {
			PGE_NOT_OPEN,
			PGE_WRITE_ONLY,
			PGE_NO_FILE,
			PGE_BROKEN_FILE_HEADER,
			PGE_BROKEN_FILE
		};

		enum class AddError: u16 {
			PAE_NOT_OPEN,
			PAE_READ_ONLY,
			PAE_INVALID_FILE_NAME
		};

		using Source		= Unique<BF::IReadable>;
		using Destination	= Unique<BF::IWritable>;

		Archive();

		Archive(String const& passkey, Source&& in, Destination&& out, Nullable<PackInfo> const& info = null, PackedEntry::Mode mode = {});
		Archive(String const& passkey, Source&& in);
		Archive(String const& passkey, Destination&& out, PackInfo const& info = {}, PackedEntry::Mode mode = {});

		~Archive();

		Nullable<LoadError> open(String const& passkey, Source&& in, Destination&& out, Nullable<PackInfo> const& info = null, PackedEntry::Mode mode = {});
		Nullable<LoadError> open(String const& passkey, Source&& in);
		Nullable<LoadError> open(String const& passkey, Destination&& out, PackInfo const& info = {}, PackedEntry::Mode mode = {});

		Result<FileEntry, GetError> tryGet(UTF8String path);
		Nullable<AddError> tryAdd(UTF8String path, FileEntry const& file);
		Nullable<AddError> tryAdd(UTF8String path, Bytes<> const& data, Nullable<PackedEntry::Mode> const& mode = null);

		Archive&	remove(UTF8String path);
		bool		contains(UTF8String path) const;

		Nullable<UTF8StringList> files() const;

		Archive& close();

		bool cacheLoadedFiles = false;

		constexpr bool exists() const	{return isOpen;		}
		constexpr operator bool() const	{return exists();	}

		static UTF8String normalized(UTF8String path);

		static String makePasskey(String password, usize rounds = 8);

		static bool validate(UTF8String const& path);

	private:
		bool						isOpen = false;
		String						key;
		Nullable<PackInfo>			pack;
		Source						in;
		Destination					out;
		UTF8Dictionary<File>		inBuf;
		UTF8Dictionary<FileEntry>	outBuf;
		PackedEntry::Mode			baseMode;
	};
}

#endif
