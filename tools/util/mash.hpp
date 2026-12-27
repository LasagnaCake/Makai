#define MAKAILIB_MAIN_NO_POPUPS
#include <makai/makai.hpp>
#include <makai/main.hpp>

using namespace Makai;

constexpr auto const VER = Makai::Data::Version{1};

struct MashMain: AMain {
	static Makai::Data::Value configBase() {
		Makai::Data::Value cfg;
		cfg["help"]	= false;
		return cfg;
	}

	static void translationBase(Makai::CLI::Parser::Translation& tl) {
		tl["H"]	= "help";
	}

	void write(Makai::String const& str) const override {
		Makai::IO::write(str);
	}

	MashMain(Makai::CLI::Parser& cli): AMain(cli) {
		translationBase(cli.tl);
		baseArgs = configBase();
		showDialogOnError = false;
	}
	void doHelp(Makai::Data::Value const& args) {
		writeLine("Makai Shell Commands - V" + VER.serialize().get<Makai::String>());
		writeLine("Available commands:");
	}

	void run(Makai::Data::Value const& args) override {
	}
};

Makai_bindMain(MashMain)
