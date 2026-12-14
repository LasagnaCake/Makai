#include <makai/makai.hpp>
#include "base.cc"

using namespace Makai::Anima::V2;
using namespace Toolchain::Compiler::Breve;

using namespace Toolchain;

constexpr auto const VER = Makai::Anima::V2::Core::Info::BREVEC_VER;

static Makai::Data::Value configBase() {
	Makai::Data::Value cfg;
	cfg["help"]		= false;
	cfg["strip"]	= false;
	cfg["output"]	= "output/**{{name}}";
	cfg["src"]		= Makai::Data::Value::array();
	cfg["level"]	= "full";
	cfg["web"]		= false;
	cfg["pretty"]	= false;
	return cfg;
}

static void translationBase(Makai::CLI::Parser::Translation& tl) {
	tl["H"]	= "help";
	tl["l"]	= "level";
	tl["o"]	= "output";
	tl["s"]	= "src";
	tl["S"]	= "strip";
	tl["P"]	= "pretty";
	tl["W"]	= "web";
	tl["!"]	= "pipe";
}

static void doHelpMessage() {
	DEBUGLN("Breve Compiler - V" + VER.serialize().get<Makai::String>());
	DEBUGLN("Usage:\n");
	DEBUGLN(R"(brevec <file> [-o <name>] [-l <level>] [-*s <dirs> ...] [-S] [-W])");
	DEBUGLN("\nWhere:");
	DEBUGLN(R"#(<file>:            Path to the source file)#");
	DEBUGLN(R"#([-o <name>]:       Output file name)#");
	DEBUGLN(R"#([-l <level>]:      Compilation level (bpt|bir|min) (Only use last level, for assembly output))#");
	DEBUGLN(R"#([-*s <dirs> ...]:  Additional directories to look for source files in)#");
	DEBUGLN(R"#([-W]:              Output web-compatible .anp files)#");
	DEBUGLN(R"#([-S]:              Strip file of superfluous content (symbol names, local functions, etc.))#");
	DEBUGLN(R"#([-!]:              File is piped from standard input)#");
}

int main(int argc, char** argv) try {
	if (CTL::CPP::Debug::debugged())
		CTL::CPP::Debug::Traceable::trap = true;
	Makai::CLI::Parser cli(argc, argv);
	translationBase(cli.tl);
	auto cfg = cli.parse(configBase());
	auto const dirs = cfg["src"].getArray().toList<Makai::String>();
	Transformer::Import::importer = [&dirs] (auto const path) -> File {
		static Makai::Dictionary<File> cache;
		if (path.empty()) throw Makai::Error::FailedAction("Module name is empty!");
		if (cache.contains(path)) return cache[path];
		if (Makai::OS::FS::exists(path + ".bv"))
			return cache[path] = parseFile(path + ".bv", Makai::File::getText(path + ".bv"));
		auto const brevecDir = Makai::OS::FS::sourceLocation() + "/anima/breve/lib";
		if (Makai::OS::FS::exists(brevecDir + "/" + path + ".bv"))
			return cache[path] = parseFile(brevecDir + "/" + path + ".bv", Makai::File::getText(brevecDir + "/" + path + ".bv"));
		for (auto& dir: dirs)
			if (Makai::OS::FS::exists(dir + "/" + path + ".bv"))
				return cache[path] = parseFile(dir + "/" + path + ".bv", Makai::File::getText(dir + "/" + path + ".bv"));
		throw Makai::Error::FailedAction("Failed to find module '" + path + "'");
	};
	if (cfg.fetch("help", false) or cfg["__args"].empty() or cfg["__args"][0] == "help")
		doHelpMessage();
	else {
		DEBUGLN("Here!");
		if (cfg["__args"].empty() and !cfg.contains("pipe"))
			throw Makai::Error::NonexistentValue("No file given!");
		auto const file =
			cfg.contains("pipe")
		?	Makai::IO::readAll().orElse("")
		:	Makai::OS::FS::standardize(
				cfg["__args"][0].get<Makai::String>(),
				Makai::OS::FS::PathSeparator::PS_POSIX
			)
		;
		DEBUGLN("Compiling file \"", file, "\"...");
		auto const level = cfg.fetch<Makai::String>("level", "full");
		auto const outName = Makai::Regex::replace(
			cfg["output"].getString(),
			R"(\*\*\{\{name\}\})",
			file
				.splitAtLast('/').back()
				.splitAtLast('.').front()
		);
		auto const outPath = Makai::OS::FS::currentDirectory() + "/" + outName;
		DEBUGLN("Level: ", level);
		DEBUGLN("Additional Sources: [\"", dirs.join("\", \""), "\"]");
		if (level == "parse-tree" || level == "parse") {
			Makai::File::saveText(
				outPath + ".bpt",
				compile(outName, cfg.contains("pipe") ? file : Makai::File::getText(file), CompilationLevel::AV2_TCB_CCL_PARSE_TREE).toFLOWString("  ")
			);
		} else if (level == "intermediate" || level == "ir") {
			Makai::File::saveText(
				outPath + ".bir",
				compile(outName, cfg.contains("pipe") ? file : Makai::File::getText(file), CompilationLevel::AV2_TCB_CCL_INTERMEDIATE).toFLOWString("  ")
			);
		} else if (level == "minima" || level == "min") {
			Makai::File::saveText(
				outPath + ".min",
				compile(outName, cfg.contains("pipe") ? file : Makai::File::getText(file), CompilationLevel::AV2_TCB_CCL_MINIMA).getString()
			);
		} else {
			Makai::Data::Value::Padding pad;
			if (cfg.fetch("pretty", false))
				pad = Makai::String("  ");
			auto const out = compile(outName, cfg.contains("pipe") ? file : Makai::File::getText(file));
			if (!cfg.fetch("web", false))
				Core::BinaryFormat::toBytes(out, cfg.fetch("strip", false))
					.then(
						[&] (auto const& e) {
							Makai::File::saveBinary(
								outPath + ".anpb",
								e
							);
						}
					).onError(
						[] (auto const& e) {
							throw Makai::Error::FailedAction(e.message, CTL_CPP_PRETTY_SOURCE);
						}
					)
				;
			else Makai::File::saveText(
				outPath + ".anp",
				out.serialize(!cfg.fetch("strip", false)).toFLOWString(pad)
			);
		}
	}
	return 0;
} catch (Makai::Error::Generic const& e) {
	DEBUGLN(e.report());
	return -1;
} catch (Makai::Exception const& e) {
	DEBUGLN(e.what());
	return -1;
}
