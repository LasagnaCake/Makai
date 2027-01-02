#ifndef CTL_IO_CONSOLE_H
#define CTL_IO_CONSOLE_H

#include "../namespace.hpp"
#include "../meta/fold.hpp"
#include "../os/cfile.hpp"
#include "../container/strings/string.hpp"
#include "../container/function.hpp"
#include "../container/nullable.hpp"
#include "ansi.hpp"

CTL_NAMESPACE_BEGIN

namespace IO {
	struct Logger {
		enum class Level: u64 {
			LL_NONE = Cast::as<u64>(-1),
			LL_ALL = 0,
			LL_DEBUG,
			LL_INFO,
			LL_WARNING,
			LL_ERROR,
			LL_CRITICAL,
		};

		struct Config {
			Nullable<Acquisition<String>> time;
		};

		constexpr static String asLevelText(Level const log) {
			switch (log) {
				using enum Level;
				case LL_DEBUG:		return *ANSI::MAGENTA + "!> [: DEBUG :]" + *ANSI::NONE;
				case LL_INFO:		return *ANSI::BLUE + "!> [: INFO :]" + *ANSI::NONE;
				case LL_WARNING:	return *ANSI::YELLOW + "!> [: WARN :]" + *ANSI::NONE;
				case LL_ERROR:		return *ANSI::RED + "!> [: ERROR :]" + *ANSI::NONE;
				case LL_CRITICAL:	return *ANSI::UH_OH + "!> [: CRITICAL :]" + *ANSI::NONE;
				default:
				case LL_NONE:		return "";
			}
		}

		BaseCStream& out;
		Level level = Level::LL_CRITICAL;
		Config config;

		void put(cstring const data, usize const size) const {
			cout().tryWrite(data, size);
		}

		template <usize N>
		void put(scstring<N> const& what) const {
			put(what, N);
		}

		template <class T> void put(T const& what) const;

		template <class T>
		void put(T const& what) const
		requires (
			requires (T t) {
				{put(t.data(), t.size())};
			}
		) {
			put(what.data(), what.size());
		}

		template <class... TArgs>
		void write(TArgs const&... args) const {
			(..., put(CTL::toString(args)));
		}

		template <class... TArgs>
		void writeLine(TArgs const&... args) const {
			writeLine(args..., "\n");
		}

		template <class... TArgs>
		constexpr void log(Level const lvl, TArgs const&... args) const
	 	requires (sizeof...(TArgs) > 0) {
			if (level == Level::LL_NONE) write(args...);
			if (lvl > level) write((config.time ? config.time.value().invoke() + " " : String()), asLevelText(lvl), " :: ", args...);
		}

		template <Level LEVEL, class... TArgs>
		constexpr void log(TArgs const&... args) const {
			log(LEVEL, args...);
		}

		template <Level const LEVEL, class... TArgs>
		constexpr void logLine(TArgs const&... args) const {
			log<LEVEL>(args..., "\n");
		}

		static Logger& console() {
			static Logger out{cout()};
			return out;
		}

	private:
	};
}

CTL_NAMESPACE_END

#endif // CTL_IO_CONSOLE_H
