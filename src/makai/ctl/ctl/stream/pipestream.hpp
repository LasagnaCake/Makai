#ifndef CTL_STREAM_PIPESTREAM_H
#define CTL_STREAM_PIPESTREAM_H

#include "core.hpp"
#include "../os/cpipe.hpp"
#include "../container/strings/strings.hpp"
#include "../container/lists/lists.hpp"
#include "../container/nullable.hpp"
#include <cstdio>

CTL_NAMESPACE_BEGIN

enum class PipeMode {
	FM_TEXT,
	FM_BINARY
};

namespace Impl {
	template <PipeMode F, class T = Meta::If<F == PipeMode::FM_TEXT, String, Bytes<>>>
	struct InputPipeStream: IInputStream<T> {
		constexpr static bool const BINARY = F == PipeMode::FM_BINARY;

		using IInputStream<T>::read;

		virtual ~InputPipeStream() {}

		InputPipeStream() {}

		InputPipeStream(String const& path) {open(path);}

		constexpr InputPipeStream& open(String const& path) {
			pipe.open(path.cstr(), BINARY ? "rb" : "r");
			return *this;
		}

		constexpr InputPipeStream& close() {
			pipe.close();
			return *this;
		}

		constexpr Nullable<T> tryRead(usize const count) override {
			if (!isOpen()) return null;
			T out;
			out.resize(count, 0);
			if (auto const total = pipe.tryRead(out.data(), count))
				return out.resize(*total);
			return null;
		}

		constexpr void go(usize const pos = 0) override {
			if (!isOpen()) return;
			pipe.go(pos);
		}

		constexpr usize position() const override {
			if (!isOpen()) return -1;
			return ftell(pipe.handle());
		}

		constexpr bool isOpen() const override {
			return pipe.isOpen();
		}

		constexpr bool atEnd() const override {
			return pipe.atEnd();
		}

	private:
		CPipe pipe;
	};

	template <PipeMode F, class T = Meta::If<F == PipeMode::FM_TEXT, ConstSpan<char>, ConstSpan<byte>>>
	struct OutputPipeStream: IOutputStream<T> {
		virtual ~OutputPipeStream() {}

		constexpr static bool const BINARY = F == PipeMode::FM_BINARY;

		OutputPipeStream() {}

		OutputPipeStream(String const& path, bool const append = false) {open(path, append);}

		constexpr OutputPipeStream& open(String const& path, bool const append = false) {
			if (isOpen()) return *this;
			if (append)
				pipe.open(path.cstr(), BINARY ? "ab" : "a");
			else pipe.open(path.cstr(), BINARY ? "wb" : "w");
			return *this;
		}

		constexpr OutputPipeStream& close() {
			pipe.close();
			return *this;
		}

		constexpr void write(T const& value) override {
			if (!isOpen()) return;
			pipe.tryWrite(value.data(), value.size());
		}

		constexpr void go(usize const pos = 0) override {
			if (!isOpen()) return;
			pipe.go(pos);
		}

		constexpr usize position() const override {
			if (!pipe.isOpen()) return -1;
			return ftell(pipe.handle());
		}

		constexpr bool isOpen() const override {
			return pipe.isOpen();
		}

		constexpr bool atEnd() const override {
			return pipe.atEnd();
		}

	private:
		CPipe pipe;
	};
}

template <PipeMode F> using InputPipeStream = Impl::InputPipeStream<F>;
template <PipeMode F> using OutputPipeStream = Impl::OutputPipeStream<F>;

using InputBytePipeStream = InputPipeStream<PipeMode::FM_BINARY>;
using InputTextPipeStream = InputPipeStream<PipeMode::FM_TEXT>;

using OutputBytePipeStream = OutputPipeStream<PipeMode::FM_BINARY>;
using OutputTextPipeStream = OutputPipeStream<PipeMode::FM_TEXT>;

CTL_NAMESPACE_END

#endif
