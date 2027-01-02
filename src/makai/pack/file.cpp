#include "file.hpp"

#include "../data/data.hpp"

using namespace Makai::Pack;

using namespace Makai;

Archive::Archive() {}

Archive::~Archive() {
	close();
}

static CTL::Random::Engine::Secure& rng() {
	static CTL::Random::Engine::Secure r;
	return r;
}

Bytes<> Block::createFor(Encryption const mode) {
	Bytes<> bk;
	switch (mode) {
		case Encryption::PE_NO_ENCRYPTION: break;
		case Encryption::PE_GCM_AES256: bk.resize(12, 0); break;
	}
	for (auto& c: bk) c = (rng().next() % 0x100) & 0xFF;
	return bk;
	return Bytes<>();
}

// BUG: Encryption/Decryption is fucky-wucky desune
Nullable<Archive::LoadError> Archive::open(String const& passkey, Source&& inx, Destination&& outx, Nullable<PackInfo> const& info, PackedEntry::Mode mode) {
	if (isOpen) return LoadError::PLE_ALREADY_OPEN;
	inBuf.clear();
	outBuf.clear();
	key = passkey;
	MAKAILIB_DEBUGLN_FULL("Base -> Mode { ", enumcast(mode.compression), ", ", enumcast(mode.encryption), ", ", mode.level, " }");
	baseMode = mode;
	MAKAILIB_DEBUGLN_FULL("Base -> Mode { ", enumcast(baseMode.compression), ", ", enumcast(baseMode.encryption), ", ", baseMode.level, " }");
	if (inx)	in = inx.transfer();
	if (outx)	out = outx.transfer();
	if (in) {
		MAKAILIB_DEBUG_BLOCK_FULL {
			auto block = Makai::Convert::toBase<Makai::Convert::Base::CB_BASE16>(in->read(32));
			block = "   " + block.portion(2).portion(8).portion(2).join({StringList::from("\n")}).join(StringList::from(" ")).join(" ");
			MAKAILIB_DEBUGLN_FULL(block);
			in->go(1);
			auto const e = *Entry::build(*in);
			MAKAILIB_DEBUGLN_FULL("Fetching header @ location [", (u64)e.start, "], size [", (u64)e.size, "]...");
			in->go(0);
		}
		auto const pp = BF::init<PackInfo>(*in);
		if (!pp) return LoadError::PLE_BROKEN_HEADER;
		pack = *pp;
		auto const gpack = pack.value();
		MAKAILIB_DEBUGLN_FULL("Magic Words: [", String((cstring)&gpack.token, sizeof(gpack.token)).replace('\0', '.'), "]");
		if (!gpack.valid())
			return LoadError::PLE_FILE_IS_NOT_A_PACK;
		MAKAILIB_DEBUGLN_FULL((u64)FILE_FORMAT_VERSION.major, " < ", (u64)gpack.version.major, " -> ", FILE_FORMAT_VERSION.major < gpack.version.major);
		if (FILE_FORMAT_VERSION.major < gpack.version.major)
			return LoadError::PLE_FILE_IS_TOO_NEW;
		if (auto const dir = gpack.directory.fromBytes(*in)) {
			auto const ddx = dir.value();
			auto const files = unpack(ddx.files, *in);
			auto const nblock = ddx.names.fromBytes(*in);
			auto const bbx = ddx.block.fromBytes(*in);
			UTF8StringList names;
			if (!bbx) return LoadError::PLE_BROKEN_DIR_STRUCTURE;
			if (nblock && files) {
				auto const nx = *nblock;
				MAKAILIB_DEBUGLN_FULL("Expected [", ddx.packed, "], got [", nx.size(), "]");
				if (nx.size() != ddx.packed)
					return LoadError::PLE_BROKEN_FILE_NAMES;
				MAKAILIB_DEBUGLN_FULL("Directory -> Mode { ", enumcast(ddx.mode.compression), ", ", enumcast(ddx.mode.encryption), ", ", ddx.mode.level, " }");
				auto const qe = Pack::unpack(nx, *bbx, key, ddx.mode.encryption, ddx.mode.compression, ddx.mode.level);
				if (!qe) return LoadError::PLE_BROKEN_FILE_NAMES;
				auto const fnb = *qe;
				MAKAILIB_DEBUGLN_FULL("Expected [", ddx.unpacked, "], got [", fnb.size(), "]");
				if (fnb.size() != ddx.unpacked)
					return LoadError::PLE_BROKEN_FILE_NAMES;
				if (ddx.hash != hashOf(Makai::rospan(fnb)))
					 return LoadError::PLE_INVALID_FILE_NAMES;
				auto const fnames = fnb.split(0);
				names.resize(fnames.size());
				for (auto const& name: fnames) {
					MAKAILIB_DEBUGLN_FULL(UTF8String::fromBytes(name));
					names.pushBack(UTF8String::fromBytes(name));
				}
			} else return LoadError::PLE_BROKEN_DIR_STRUCTURE;
			auto const fx = *files;
			for (usize i = 0; i < Makai::Math::lowest(fx.size(), names.size()); ++i)
				inBuf[names[i]] = fx[i];
		} else return LoadError::PLE_BROKEN_DIR_HEADER;
	} else pack = info.orElse({});
	isOpen = true;
	return null;
}

Nullable<Archive::LoadError> Archive::open(String const& passkey, Source&& inx) {
	return open(passkey, move(inx), {}, null);
}

Nullable<Archive::LoadError> Archive::open(String const& passkey, Destination&& outx, PackInfo const& info, PackedEntry::Mode mode) {
	return open(passkey, {}, move(outx), info, mode);
}

Nullable<Bytes<>> File::unpackFrom(BF::IReadable& reader, String const& key) const {
	auto const bbx = block.fromBytes(reader);
	if (!bbx) return null;
	auto const block = bbx.value();
	if (auto const fdat = contents.fromBytes(reader)) {
		Nullable<Bytes<>> fout;
		auto const fe = *fdat;
		if (fe.size() != packed) return null;
		fout = Pack::unpack(fe.span(), block, key, mode.encryption, mode.compression, mode.level);
		if (!fout) return null;
		auto const fdo = fout.value();
		if (fdo.size() != unpacked) return null;
		if (hashOf(fdo.span()) != hash) return null;
		return fout;
	} else return null;
}

UTF8String Archive::normalized(UTF8String path) {
	return Makai::Regex::replace(
		path.toString(),
		R"##((\\\/)+)##",
		"/"
	);
}

bool Archive::validate(UTF8String const& path) {
	for (auto const& c: path) {
		if (
			c == UTF8Char{'|'}
		or	c == UTF8Char{'>'}
		or	c == UTF8Char{'<'}
		or	c == UTF8Char{':'}
		or	c == UTF8Char{'?'}
		or	c == UTF8Char{'"'}
		or	c.value() < 0x20
		) return false;
	}
	return true;
}

Result<Archive::FileEntry, Archive::GetError> Archive::tryGet(UTF8String path) {
	if (!isOpen) return GetError::PGE_NOT_OPEN;
	path = normalized(path);
	if (outBuf.contains(path))
		return outBuf[path];
	if (!in) return GetError::PGE_WRITE_ONLY;
	else if (inBuf.contains(path)) {
		auto const fheader = inBuf[path];
		if (auto const fdat = fheader.unpackFrom(*in, key)) {
			FileEntry fe = {*fdat, fheader.mode};
			if (cacheLoadedFiles) outBuf[path] = fe;
			return fe;
		} else return GetError::PGE_BROKEN_FILE;
	} else return GetError::PGE_NO_FILE;
}

Nullable<Archive::AddError> Archive::tryAdd(UTF8String path, Archive::FileEntry const& file) {
	if (!isOpen) return AddError::PAE_NOT_OPEN;
	if (!out) return AddError::PAE_READ_ONLY;
	if (!validate(path)) return AddError::PAE_INVALID_FILE_NAME;
	path = normalized(path);
	outBuf[path] = file;
	return null;
}

Nullable<Archive::AddError> Archive::tryAdd(UTF8String path, Bytes<> const& data, Nullable<PackedEntry::Mode> const& mode) {
	return tryAdd(path, {data, mode.orElse(baseMode)});
}

Archive& Archive::remove(UTF8String path) {
	if (!isOpen) return *this;
	path = normalized(path);
	inBuf.erase(path);
	outBuf.erase(path);
	return *this;
}

bool Archive::contains(UTF8String path) const {
	if (!isOpen) return false;
	path = normalized(path);
	return (inBuf.contains(path) or outBuf.contains(path));
}

Nullable<UTF8StringList> Archive::files() const {
	if (!isOpen) return null;
	UTF8Dictionary<bool> checked;
	for (auto const& [file, _]: outBuf)
		checked[file] = true;
	for (auto const& [file, _]: inBuf)
		if (!checked.contains(file))
			checked[file] = true;
	auto const chk = checked.keys();
	return chk;
}

Archive& Archive::close() {
	if (!isOpen) return *this;
	if (out) {
		BF::Encoder<PackInfo> builder(*out);
		builder
			.begin()
			.run([&] (BF::Encoder<PackInfo>& builder) {
				builder.file = pack.orElse({});
				if (!pack) MAKAILIB_DEBUGLN_FULL("[Pingas Moment!] Unexpected item in bagging area -> utilizing default thneed...");
				Directory dd;
				dd.mode = baseMode;
				dd.hash = 0;
				MAKAILIB_DEBUGLN_FULL("Directory -> Mode { ", enumcast(dd.mode.compression), ", ", enumcast(dd.mode.encryption), ", ", dd.mode.level, " }");
				List<Entry> packedFiles;
				Bytes<> fileNames;
				for (auto const& file: files().orElse({})) {
					tryGet(file)
						.then([&] (auto const& fd) -> void {
							File fzx;
							fzx.unpacked = fd.data.size();
							fzx.mode = fd.mode;
							auto const blk = Block::createFor(fd.mode.encryption);
							fzx.hash = hashOf(fd.data.span());
							auto const pk = Pack::pack(fd.data.span(), blk, key, fd.mode.encryption, fd.mode.compression, fd.mode.level);
							MAKAILIB_DEBUGLN_FULL("File -> Mode { ", enumcast(fd.mode.compression), ", ", enumcast(fd.mode.encryption), ", ", fd.mode.level, " }");
							if (!pk) throw Error::FailedAction("Failed to pack file!");
							pk.then([&] (auto const& cd) -> void {
									// Only for testing
									MAKAILIB_DEBUG_BLOCK_FULL {
										auto const pppp = Pack::unpack(cd.span(), blk, key, fd.mode.encryption, fd.mode.compression, fd.mode.level);
										if (!pppp) throw Error::FailedAction("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
									}
									fzx.packed = cd.size();
									fzx.contents = {builder.append(cd)};
									fzx.block = {builder.append(blk)};
								})
							;
							packedFiles.pushBack(builder.put(fzx));
							fileNames.appendBack(file.toString().toBytes());
						})
						.onError([] (auto const& e) {
							switch (e) {
								using enum Pack::Archive::GetError;
								case PGE_NOT_OPEN:				throw Error::FailedAction("Archive is not open!");
								case PGE_WRITE_ONLY:			throw Error::FailedAction("Archive is write-only!");
								case PGE_NO_FILE:				throw Error::FailedAction("File does not exist!");
								case PGE_BROKEN_FILE_HEADER:	throw Error::FailedAction("Broken file header!");
								case PGE_BROKEN_FILE:			throw Error::FailedAction("Broken file contents!");
								default:						throw Error::FailedAction("Some mysterious error!");
							}
						})
					;
				}
				dd.unpacked = fileNames.size();
				dd.hash = hashOf(Makai::rospan(fileNames));
				auto const dblk = Block::createFor(dd.mode.encryption);
				auto const pfn = Pack::pack(Makai::rospan(fileNames), dblk, key, dd.mode.encryption, dd.mode.compression, dd.mode.level);
				if (!pfn) throw Error::FailedAction("Failed to add file names!");
				pfn.then([&] (auto const& ef) {
					// Only for testing
					MAKAILIB_DEBUG_BLOCK_FULL {
						auto const pppp = Pack::unpack(ef.span(), dblk, key, dd.mode.encryption, dd.mode.compression, dd.mode.level);
						if (!pppp) throw Error::FailedAction("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
					}
					dd.block = BF::RawBytes{builder.append(dblk)};
					dd.names = {builder.append(ef)};
					dd.files = {builder.append(packedFiles)};
					dd.packed = ef.size();
				});
				builder.file.directory = {builder.put(dd)};
			})
			.end()
		;
	}
	isOpen = false;
	inBuf.clear();
	outBuf.clear();
	return *this;
}

String Archive::makePasskey(String key, usize rounds) {
	if (!rounds) rounds = 1;
	while (rounds--)
		key = Data::hashed(
			Data::encode(
				Data::hmac(
					key,
					Data::hashed(
						key,
						Data::HashMode::HM_SHA3_512
					), Data::HashMode::HM_SHA3_512
				).reverse().toBytes(),
				Data::EncodingType::ET_BASE64
			),
			Data::HashMode::HM_SHA3_512
		);
	return key;
}
