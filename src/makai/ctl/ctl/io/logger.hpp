#ifndef CTL_IO_CONSOLE_H
#define CTL_IO_CONSOLE_H

#include "../namespace.hpp"
#include "../meta/fold.hpp"
#include "../cpperror.hpp"
#include "../interface/core.hpp"
#include "../os/cfile.hpp"

CTL_NAMESPACE_BEGIN

namespace IO {
	enum class LogLevel: u64 {
		LL_NONE = Cast::as<u64>(-1),
		LL_ALL = 0,
		LL_DEBUG,
		LL_INFO,
		LL_WARNING,
		LL_ERROR,
		LL_CRITICAL,
	};

	constexpr String asText(LogLevel const log) {
		switch (log) {
			using enum LogLevel;
			case LL_DEBUG:		return "!> [ LOG::<DEBUG> ]";
			case LL_INFO:		return "!> [ LOG::<INFO> ]";
			case LL_WARNING:	return "!> [ LOG::<WARN> ]";
			case LL_ERROR:		return "!> [ LOG::<ERROR> ]";
			case LL_CRITICAL:	return "!> [ LOG::<CRITICAL> ]";
			default:
			case LL_NONE:		return "";
		}
	}

	struct Logger {
		BaseCStream& out;
		LogLevel level = LogLevel::LL_CRITICAL;

		void write(cstring const data, usize const size) {
			cout().tryWrite(data, size);
		}

		template <usize N>
		void write(scstring<N> const& what) {
			write(what, N);
		}

		template <class T> void write(T const& what);

		template <class T>
		void write(T const& what)
		requires (
			requires (T t) {
				{write(t.data(), t.size())};
			}
		) {
			write(what.data(), what.size());
		}

		template <class... TArgs>
		constexpr void log(LogLevel const level, TArgs const&... args) const
	 	requires (sizeof...(TArgs) > 0) {
			if (logLevel == LogLevel::LL_NONE) write(args...);
			if (level > logLevel) write(asLogName(level), " :: ", args...);
		}

		template <LogLevel LEVEL, class... TArgs>
		constexpr void log(TArgs const&... args) const {
			log(LEVEL, args...);
		}

		template <LogLevel const LEVEL, class... TArgs>
		constexpr void logLine(TArgs const&... args) const {
			log<LEVEL>(args..., "\n");
		}

		static Logger& console() {
			static Logger out{cout()};
			return out;
		}
	};
}

CTL_NAMESPACE_END

#endif // CTL_IO_CONSOLE_H
