#ifndef MAKAILIB_MAIN_H
#define MAKAILIB_MAIN_H

#include "makai.hpp"

namespace Makai {
	/// @brief Supplied main() structure.
	struct AMain {
		enum class LogLevel: u64 {
			LL_NONE = Cast::as<u64>(-1),
			LL_ALL = 0,
			LL_DEBUG,
			LL_INFO,
			LL_WARNING,
			LL_ERROR,
			LL_CRITICAL,
		};

		LogLevel logLevel = LogLevel::LL_CRITICAL;

		/// @brief Whether to show a dialog box on error.
		bool showDialogOnError	= true;
		/// @brief Base arguments to add to main function.
		Data::Value baseArgs	= Data::Value::object();
		/// @brief CLI parser.
		CLI::Parser& cli;

		/// @brief Initializes main.
		/// @param parser Command-line parser.
		AMain(CLI::Parser& parser): cli(parser) {}

		/// @brief Destructor.
		virtual ~AMain() {}

		/// @brief Prints a string of text to the command-line.
		/// @param what what to print.
		virtual void write(Makai::String const& what) const {
			IO::write(what);
		}

		/// @brief Prints a series of values to the command line.
		/// @tparam TArgs... argument types.
		/// @param args... what to print.
		template <class... TArgs>
		constexpr void write(TArgs const&... args) const
		requires ((sizeof...(TArgs) > 1) || (Type::Different<Meta::First<TArgs...>, String>)) {
			(write(toString(args)), ...);
		}

		/// @brief Prints a series of values to the command line, followed by a new line.
		/// @tparam TArgs... argument types.
		/// @param args... what to print.
		template <class... TArgs>
		constexpr void writeLine(TArgs const&... args) const {
			write(args..., "\n");
		}
		template <class... TArgs>
		constexpr void log(LogLevel const level, TArgs const&... args) const
	 	requires (sizeof...(TArgs) > 0) {
			if (logLevel == LogLevel::LL_NONE) write(args...);
			if (level > logLevel) write(asLogName(level), " :: ", args...);
		}

		/// @brief Prints a series of values to the command line.
		/// @tparam LEVEL Log level.
		/// @tparam TArgs... argument types.
		/// @param args... what to print.
		template <LogLevel LEVEL, class... TArgs>
		constexpr void log(TArgs const&... args) const {
			log(LEVEL, args...);
		}

		/// @brief Prints a series of values to the command line, followed by a new line.
		/// @tparam LEVEL Log level.
		/// @tparam TArgs... argument types.
		/// @param args... what to print.
		template <LogLevel const LEVEL, class... TArgs>
		constexpr void logLine(TArgs const&... args) const {
			log<LEVEL>(args..., "\n");
		}

		/// @brief Called when program runs.
		/// @param args Arguments passed to the program, as parsed by the CLI parser.
		virtual void run(Data::Value const& args) = 0;

		/// @brief Causes an error when called.
		/// @param message Error message to display to user.
		template <Type::Derived<Error::Generic> T = Error::FailedAction>
		[[noreturn]]
		static void error(String const& message) {
			throw T(message);
		}

		/// @brief Wrapper.
		inline int main() try {
			if (Makai::CPP::Debug::hasDebugger())
				Makai::CPP::Debug::Traceable::trap = true;
			run(cli.parse(baseArgs));
			return 0;
		} catch (Makai::Error::Generic const& e) {
			#ifndef MAKAILIB_MAIN_NO_POPUPS
			if (showDialogOnError)
				Makai::Popup::showError(e.report());
			else
			#endif
				writeLine(e.report());
			return -1;
		} catch (Makai::Exception const& e) {
			#ifndef MAKAILIB_MAIN_NO_POPUPS
			if (showDialogOnError)
				Makai::Popup::showError(e.what());
			else
			#endif
				writeLine(e.what());
			return -1;
		}

		/// @brief Actual main implementation.
		template <Type::Derived<AMain> TApp>
		static inline int main(int argc, char** argv) {
			Makai::CLI::Parser parser{static_cast<usize>(argc), argv};
			TApp app{parser};
			return app.main();
		}

	private:
		constexpr static String asLogName(LogLevel const log) {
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
	};
}

/// @brief Implements main.
#define Makai_bindMain(MAIN_APP_TYPE) int main(int argc, char** argv) {return Makai::AMain::main<MAIN_APP_TYPE>(argc, argv);}

#endif
