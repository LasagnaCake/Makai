#include <cryptopp/aes.h>
#include <cryptopp/zlib.h>
#include <cryptopp/modes.h>
#include <cryptopp/sha3.h>
#include <cryptopp/gcm.h>
#include <cryptopp/randpool.h>
#include <cryptopp/filters.h>

#include "core.hpp"

#include "../data/encdec.hpp"
#include "../data/hash.hpp"

using namespace CryptoPP;

using namespace Makai;

using namespace Pack;
#ifdef MAKAILIB_DEBUG_ABSOLUTELY_EVERYTHING
#define HANDLE_CRYPTOPP_ERROR(e) throw Error::FailedAction(e.what())
#else
#define HANDLE_CRYPTOPP_ERROR(e) return null
#endif

u64 Makai::Pack::hashOf(ConstByteSpan<> const& data) {
	return CTL::hash(data);
}

template<class T>
static Nullable<Bytes<>> streamTransform(
	ConstByteSpan<> const&	data,
	String const&			password	= "",
	Bytes<>					block		= {},
	bool					pad			= false
) try {
	std::string result;
	T tf;
	String pass = password;
	pass.resize(tf.MaxKeyLength(), ' ');
	block.resize(16, ' ');
	tf.SetKeyWithIV((ref<byte>)pass.data(), pass.size(), (ref<byte>)block.data(), block.size());
	StringSource ss(
		data.data(),
		data.size(),
		true,
		new StreamTransformationFilter(
			tf,
			new StringSink(result),
			pad ? StreamTransformationFilter::PKCS_PADDING : StreamTransformationFilter::NO_PADDING
		)
	);
	return Bytes<>((ref<byte>)result.data(), result.size());
} catch (std::exception const& e) {
	HANDLE_CRYPTOPP_ERROR(e);
}

template<class T, class F>
static Nullable<Bytes<>> afTransform(
	ConstByteSpan<> const&	data,
	String const&			password	= "",
	Bytes<>					block		= {}
) try {
	std::string result;
	T ff;
	String pass = password;
	pass.resize(ff.MaxKeyLength(), ' ');
	block.resize(12, ' ');
	ff.SetKeyWithIV((ref<byte>)pass.data(), pass.size(), (ref<byte>)block.data(), block.size());
	StringSource ss(
		data.data(),
		data.size(),
		true,
		new F(
			ff,
			new StringSink(result)
		)
	);
	return Bytes<>((ref<byte>)result.data(), result.size());
} catch (std::exception const& e) {
	HANDLE_CRYPTOPP_ERROR(e);
}

using Flator = Unique<BufferedTransformation>;

template<class T, bool I>
static Flator getFlator(std::string& result, uint8 const level) {
	if constexpr (I)
		return Flator::create<T>(new StringSink(result));
	else return Flator::create<T>(new StringSink(result), level);
}

template <bool I>
using Zip = Meta::If<I, Inflator, Deflator>;

template<bool I>
static Nullable<Bytes<>> flate(
	ConstByteSpan<> const&	data,
	Compression const&		method	= Compression::PC_ZIP,
	uint8					level	= 9
) try {
	if (method == Compression::PC_NO_COMPRESSION) return Bytes<>(data);
	level = Makai::Math::clamp<uint8>(level, 0, 9);
	std::string result;
	Flator flator;
	switch (method) {
	default: return Bytes<>(data);
	case Compression::PC_ZIP: flator = getFlator<Zip<I>, I>(result, level); break;
	}
	StringSource ssrc(
		data.data(),
		data.size(),
		true,
		new Redirector(*flator)
	);
	flator->MessageEnd();
	return Bytes<>((ref<byte>)result.data(), result.size());
} catch (std::exception const& e) {
	HANDLE_CRYPTOPP_ERROR(e);
}

template<typename T>
static Nullable<Bytes<>> streamEncrypt(
	ConstByteSpan<> const&	data,
	String const&			password	= "",
	Bytes<> const&			block		= {},
	bool					pad			= false
) {
	return streamTransform<typename T::Encryption>(data, password, block, pad);
}

template<typename T>
static Nullable<Bytes<>> streamDecrypt(
	ConstByteSpan<> const&	data,
	String const&			password	= "",
	Bytes<> const&			block		= {},
	bool					pad			= false
) {
	return streamTransform<typename T::Decryption>(data, password, block, pad);
}


template<typename T>
static Nullable<Bytes<>> afEncrypt(
	ConstByteSpan<> const&	data,
	String const&			password	= "",
	Bytes<> const&			block		= {}
) {
	return afTransform<typename T::Encryption, AuthenticatedEncryptionFilter>(data, password, block);
}

template<typename T>
static Nullable<Bytes<>> afDecrypt(
	ConstByteSpan<> const&	data,
	String const&			password	= "",
	Bytes<> const&			block		= {}
) {
	return afTransform<typename T::Decryption, AuthenticatedDecryptionFilter>(data, password, block);
}

Nullable<Bytes<>> Makai::Pack::encrypt(
	ConstByteSpan<> const&	data,
	Bytes<> const&			block,
	String const&			password,
	Encryption const		method
) {
	switch (method) {
		default: return null;
		case Encryption::PE_NO_ENCRYPTION:	return Bytes<>(data);
		case Encryption::PE_CBC_AES256:		return streamEncrypt<CBC_Mode<AES>>(data, password, block, true);
		case Encryption::PE_CTR_AES256:		return streamEncrypt<CTR_Mode<AES>>(data, password, block, false);
		case Encryption::PE_GCM_AES256:		return afEncrypt<GCM<AES>>(data, password, block);
	}
	return null;
}

Nullable<Bytes<>> Makai::Pack::decrypt(
	ConstByteSpan<> const&	data,
	Bytes<> const&			block,
	String const&			password,
	Encryption const		method
) {
	switch (method) {
		default: return null;
		case Encryption::PE_NO_ENCRYPTION:	return Bytes<>(data);
		case Encryption::PE_CBC_AES256:		return streamDecrypt<CBC_Mode<AES>>(data, password, block, true);
		case Encryption::PE_CTR_AES256:		return streamDecrypt<CTR_Mode<AES>>(data, password, block, false);
		case Encryption::PE_GCM_AES256:		return afDecrypt<GCM<AES>>(data, password, block);
	}
	return null;
}

Nullable<Bytes<>> Makai::Pack::compress(
	ConstByteSpan<> const&	data,
	Compression const		method,
	uint8 const				level
) {
	return flate<false>(data, method, level);
}

Nullable<Bytes<>> Makai::Pack::decompress(
	ConstByteSpan<> const&	data,
	Compression const		method,
	uint8 const				level
) {
	return flate<true>(data, method, level);
}


Nullable<Bytes<>> Makai::Pack::pack(
	ConstByteSpan<> const&	data,
	Bytes<> const&			block,
	String const&			key,
	Encryption const		enc,
	Compression const		comp,
	uint8 const				level
) {
	auto const cc = compress(data, comp, level);
	if (!cc) return null;
	return encrypt(*cc, block, key, enc);
}

Nullable<Bytes<>> Makai::Pack::unpack(
	ConstByteSpan<> const&	data,
	Bytes<> const&			block,
	String const&			key,
	Encryption const		enc,
	Compression const		comp,
	uint8 const				level
) {
	auto const cc = decrypt(data, block, key, enc);
	if (!cc) return null;
	return decompress(*cc, comp, level);
}
