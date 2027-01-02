#ifndef MAKAILIB_MAIN_H
#define MAKAILIB_MAIN_H

#include "makai.hpp"

namespace Makai {
	/// @brief Supplied main() structure.
	struct AMain {
		using LogLevel = IO::Logger::Level;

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

		virtual IO::Logger& logger() const {
			static auto& log = [] () -> IO::Logger& {
				auto& log = IO::Logger::console();
				log.config.time = log.config.time.some([] {
					return "[ " + DateTime::now().toISOString() + " ] ";
				});
				return log;
			} ();
			return log;
		}

		/// @brief Prints a string of text to the command-line.
		/// @param what what to print.
		void write(Makai::String const& what) const {
			logger().write(what);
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
			logger().log(level, args...);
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
			#endif
			logLine<LogLevel::LL_CRITICAL>("\n", e.report());
			return -1;
		} catch (Makai::Exception const& e) {
			#ifndef MAKAILIB_MAIN_NO_POPUPS
			if (showDialogOnError)
				Makai::Popup::showError(e.what());
			#endif
			logLine<LogLevel::LL_CRITICAL>("\n", e.what());
			return -1;
		}

		/// @brief Actual main implementation.
		template <Type::Derived<AMain> TApp>
		static inline int main(int argc, char** argv) {
			Makai::CLI::Parser parser{static_cast<usize>(argc), argv};
			TApp app{parser};
			return app.main();
		}
	};
}

/// @brief Implements main.
#define Makai_bindMain(MAIN_APP_TYPE) int main(int argc, char** argv) {return Makai::AMain::main<MAIN_APP_TYPE>(argc, argv);}

#endif
