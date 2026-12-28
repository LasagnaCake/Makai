#ifndef CTL_IO_CONSOLE_H
#define CTL_IO_CONSOLE_H

#include "../namespace.hpp"
#include "../meta/fold.hpp"
#include "../cpperror.hpp"
#include "../interface/core.hpp"
#include "../os/cfile.hpp"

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

		constexpr static String asLevelText(Level const log) {
			switch (log) {
				using enum Level;
				case LL_DEBUG:		return "!> [ LOG::<DEBUG> ]";
				case LL_INFO:		return "!> [ LOG::<INFO> ]";
				case LL_WARNING:	return "!> [ LOG::<WARN> ]";
				case LL_ERROR:		return "!> [ LOG::<ERROR> ]";
				case LL_CRITICAL:	return "!> [ LOG::<CRITICAL> ]";
				default:
				case LL_NONE:		return "";
			}
		}

		BaseCStream& out;
		Level level = Level::LL_CRITICAL;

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
		constexpr void log(Level const lvl, TArgs const&... args) const
	 	requires (sizeof...(TArgs) > 0) {
			if (level == Level::LL_NONE) write(args...);
			if (lvl > level) write(asLevelText(lvl), " :: ", args...);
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
	};
}

CTL_NAMESPACE_END

#endif // CTL_IO_CONSOLE_H
