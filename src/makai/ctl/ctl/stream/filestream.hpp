#ifndef CTL_STREAM_FILESTREAM_H
#define CTL_STREAM_FILESTREAM_H

#include "core.hpp"
#include "../os/cfile.hpp"
#include "../container/strings/strings.hpp"
#include "../container/lists/lists.hpp"
#include "../container/nullable.hpp"
#include <cstdio>

CTL_NAMESPACE_BEGIN

enum class FileType {
	FT_TEXT,
	FT_BINARY
};

namespace Impl {
	template <FileType F, class T = Meta::If<F == FileType::FT_TEXT, String, Bytes<>>>
	struct InputFileStream: IInputStream<T> {
		constexpr static bool const BINARY = F == FileType::FT_BINARY;

		using IInputStream<T>::read;

		virtual ~InputFileStream() {}

		InputFileStream() {}

		InputFileStream(String const& path) {open(path);}

		constexpr InputFileStream& open(String const& path) {
			file.open(path.cstr(), BINARY ? "rb" : "r");
			return *this;
		}

		constexpr InputFileStream& close() {
			file.close();
			return *this;
		}

		constexpr Nullable<T> tryRead(usize const count) override {
			if (!isOpen()) return null;
			T out;
			out.resize(count, 0);
			if (auto const total = file.tryRead(out.data(), count))
				return out.resize(*total);
			return null;
		}

		constexpr void go(usize const pos = 0) override {
			if (!isOpen()) return;
			file.go(pos);
		}

		constexpr usize position() const override {
			if (!isOpen()) return -1;
			return ftell(file.handle());
		}

		constexpr bool isOpen() const override {
			return file.isOpen();
		}

		constexpr bool atEnd() const override {
			return file.atEnd();
		}

	private:
		CFile file;
	};

	template <FileType F, class T = Meta::If<F == FileType::FT_TEXT, ConstSpan<char>, ConstSpan<byte>>>
	struct OutputFileStream: IOutputStream<T> {
		virtual ~OutputFileStream() {}

		constexpr static bool const BINARY = F == FileType::FT_BINARY;

		OutputFileStream() {}

		OutputFileStream(String const& path, bool const append = false) {open(path, append);}

		constexpr OutputFileStream& open(String const& path, bool const append = false) {
			if (isOpen()) return *this;
			if (append)
				file.open(path.cstr(), BINARY ? "ab" : "a");
			else file.open(path.cstr(), BINARY ? "wb" : "w");
			return *this;
		}

		constexpr OutputFileStream& close() {
			file.close();
			return *this;
		}

		constexpr void write(T const& value) override {
			if (!isOpen()) return;
			file.tryWrite(value.data(), value.size());
		}

		constexpr void go(usize const pos = 0) override {
			if (!isOpen()) return;
			file.go(pos);
		}

		constexpr usize position() const override {
			if (!file.isOpen()) return -1;
			return ftell(file.handle());
		}

		constexpr bool isOpen() const override {
			return file.isOpen();
		}

		constexpr bool atEnd() const override {
			return file.atEnd();
		}

	private:
		CFile file;
	};
}

template <FileType F> using InputFileStream = Impl::InputFileStream<F>;
template <FileType F> using OutputFileStream = Impl::OutputFileStream<F>;

using InputByteFileStream = InputFileStream<FileType::FT_BINARY>;
using InputTextFileStream = InputFileStream<FileType::FT_TEXT>;

using OutputByteFileStream = OutputFileStream<FileType::FT_BINARY>;
using OutputTextFileStream = OutputFileStream<FileType::FT_TEXT>;

CTL_NAMESPACE_END

#endif
