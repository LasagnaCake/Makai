#ifndef CTL_EX_BINARY_CORE_H
#define CTL_EX_BINARY_CORE_H

#include "../../ctl/exnamespace.hpp"
#include "../../ctl/ctl.hpp"

CTL_EX_NAMESPACE_BEGIN

namespace BinaryFormat {
	using IReadable = IInputStream<Bytes<>>;
	using IWritable = IOutputStream<ConstByteSpan<>>;

	struct Reader: IReadable {
		Bytes<>	input;
		usize	pointer = 0;

		bool isOpen() const override {return true;}

		Nullable<Bytes<>> tryRead(usize const count) override {
			if (pointer > input.size())
				return null;
			pointer += count;
			if (pointer > input.size())
				return input.sliced(pointer - count, -1);
			return input.sliced(pointer - count, pointer - 1);
		}

		void go(usize const pos) override {
			if (input.empty()) return;
			pointer = pos < (input.size() - 1) ? pos : input.size() - 1;
		}

		usize position() const override {return pointer;}

		bool atEnd() const override {return pointer >= (input.size() - 1);}

		Reader(Bytes<> const& input): input(input) {}
	};

	struct Writer: IWritable {
		Bytes<>&	output;
		usize		pointer = 0;

		bool isOpen() const override {return true;}

		void write(ConstByteSpan<> const& bytes) override {
			if (pointer < output.size()) {
				if (output.size() < pointer + bytes.size())
					output.reserve(pointer + bytes.size(), 0);
				MX::memmove(output.data() + pointer, bytes.data(), bytes.size());
			}
			else output.appendBack(bytes.begin(), bytes.end());
			pointer += bytes.size();
		}

		void go(usize const pos) override {
			if (output.empty()) return;
			pointer = pos < (output.size() - 1) ? pos : output.size() - 1;
		}

		usize position() const override {return pointer;}

		bool atEnd() const override {return pointer >= (output.size() - 1);}

		Writer(Bytes<>& output): output(output) {}
	};

	struct Adapter: IWritable {
		IWritable& writer;

		Adapter(IWritable& writer): writer(writer) {}

		template <class T>
		void put(T const& data) {
			write({
				(ref<byte const>)&data,
				sizeof(T)
			});
		}

		template <class T>
		void append(List<T> const& data) {
			write({
				(ref<byte const>)data.data(),
				data.size() * sizeof(T)
			});
		}

		void write(ConstByteSpan<> const& bytes) override	{return writer.write(bytes);	}
		bool isOpen() const override						{return writer.isOpen();		}
		usize position() const override						{return writer.position();		}
		void go(usize const pos) override					{return writer.go(pos);			}
	};

	struct [[CTL_PACKED_STRUCT]] Version {
		u64le major			= 0;
		u64le minor			= 0;
		u64le patch			= 0;
		u64le hotfix		= 0;
		u64le lateNightPush	= 0;
	};

	struct [[CTL_PACKED_STRUCT]] Entry {
		u64le start	= 0;
		u64le size	= 0;

		static Nullable<Entry> build(IReadable& source) {
			auto block = source.read(sizeof(Entry));
			if (block.size() < sizeof(Entry)) return null;
			Entry out;
			MX::memmove(&out, block.data(), sizeof(Entry));
			return out;
		}
	};

	template <class T>
	struct [[CTL_PACKED_STRUCT]] Header: Entry {
		Nullable<T> fromBytes(IReadable& source) const {
			source.go(start);
			u64 const sz = size < sizeof(T) ? (u64)size : sizeof(T);
			T out;
			auto const block = source.read(sz);
			if (block.size() < sz) return null;
			MX::memmove(&out, block.data(), sz);
			return out;
		}

		static Nullable<T> fetch(IReadable& source) {
			auto const head = build(source);
			if (!head) return null;
			return Header<T>(head.value()).fromBytes(source);
		}
	};

	template <class T, auto CONVERT = [] (Bytes<> const&) -> Nullable<T> {return null;}>
	struct [[CTL_PACKED_STRUCT]] Table: Entry {
		using EntryType = T;
		constexpr static auto const convert = CONVERT;

		template <class TFunc = decltype(convert)>
		Nullable<T> getEntry(IReadable& source, usize const index, TFunc const convert = CONVERT) const
		requires (
			Type::Functional<TFunc, Nullable<T>(Bytes<> const&)>
		or	Type::Functional<TFunc, T(Bytes<> const&)>
		) {
			if (index >= size) return null;
			source.go(start + index * sizeof(Entry));
			auto entryBlock = source.read(sizeof(Entry));
			if (entryBlock.size() < sizeof(Entry)) return null;
			auto const entry = *(Entry*)entryBlock.data();
			source.go(entry.start);
			auto block = source.read(entry.size);
			if (block.size() != entry.size) return null;
			return wrap<Nullable>(convert(block));
		}

		template <class TFunc = decltype(convert)>
		Nullable<List<T>> fromBytes(IReadable& source, TFunc const convert = CONVERT) const
	 	requires (
			Type::Functional<TFunc, Nullable<T>(Bytes<> const&)>
		or	Type::Functional<TFunc, T(Bytes<> const&)>
		) {
			List<T> out;
			auto const sz = (size / sizeof(Entry));
			for (usize i = 0; i < sz; ++i)
				if (auto const v = getEntry(source, i))
					out.pushBack(v.value());
				else return null;
			return wrap<Nullable>(out);
		}
	};

	namespace Convert {
		template <class T>
		constexpr T toString(Bytes<> const& block) {
			return T(
				String(
					(cstring)block.cbegin(),
					(cstring)block.cend()
				)
			);
		}

		template <class T>
		constexpr List<T> toList(Bytes<> const& block) {
			List<T> out;
			out.resize(block.size() / sizeof(T), T());
			MX::excopy<T>(out.data(), (ref<T const>)block.data(), out.size());
			return wrap<Nullable>(out);
		}

		template <class T>
		constexpr Nullable<T> toValue(Bytes<> const& block) {
			T out;
			if (block.size() < sizeof(T)) return null;
			MX::construct(&out, *(ref<T const>)block.data());
			return wrap<Nullable>(out);
		}

		template <class T>
		constexpr T toHeader(Bytes<> const& block) {
			T out;
			MX::memmove(&out, block.data(), block.size() < sizeof(T) ? block.size() : sizeof(T));
			return out;
		}
	}

	struct [[CTL_PACKED_STRUCT]] Text: Entry {
		template <Type::OneOf<String, UTF8String, UTF32String> T>
		Nullable<T> fromBytes(IReadable& source) const {
			if (!size) return {T()};
			source.go(start);
			auto block = source.read(size);
			if (block.size() != size) return null;
			return wrap<Nullable>(Convert::toString<T>(block));
		}
	};

	template <class T>
	struct [[CTL_PACKED_STRUCT]] Data: Entry {
		Nullable<List<T>> fromBytes(IReadable& source) const {
			if (!size) return {List<T>()};
			source.go(start);
			auto block = source.read(size);
			if (block.size() != size) return null;
			return wrap<Nullable>(Convert::toList<T>(block));
		}
	};

	using RawBytes = Data<u8>;

	template <Type::OneOf<String, UTF8String, UTF32String> T = String>
	using StringTable = Table<T, Convert::toString<T>>;

	template <Type::NoneOf<String, UTF8String, UTF32String> T>
	using ListTable = Table<List<T>, Convert::toList<T>>;

	template <Type::NoneOf<String, UTF8String, UTF32String> T>
	using ValueTable = Table<T, Convert::toValue<T>>;

	template <Type::NoneOf<String, UTF8String, UTF32String> T>
	using HeaderTable = Table<T, Convert::toHeader<T>>;

	using ByteBlockTable = ListTable<u8>;

	template <class T, auto F = Table<T>::convert>
	constexpr Nullable<List<T>> unpack(Table<T, F> const& table, IReadable& source) {
		return table.fromBytes(source);
	}

	template <class T>
	constexpr Nullable<List<T>> unpack(Data<T> const& data, IReadable& source) {
		return data.fromBytes(source);
	}

	template <class T>
	constexpr Nullable<T> unpack(Text const& data, IReadable& source) {
		return data.fromBytes<T>(source);
	}

	template <class T>
	constexpr Nullable<T> init(IReadable& source) {
		// BUG: Header.start is somehow zero, despite file being correct
		// Something's wrong (maybe me?)
		source.go(1);
		return Header<T>::fetch(source);
	}
}

CTL_EX_NAMESPACE_END

#endif
