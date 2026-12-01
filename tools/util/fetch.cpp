#define MAKAILIB_MAIN_NO_POPUPS
#include <makai/makai.hpp>
#include <makai/main.hpp>

using namespace Makai;

constexpr auto const VER = Makai::Data::Version{1};

enum class MashError {
	ME_NO_DIRECTORIES
};

using Response = Result<int, MashError>;

struct FetchMain: AMain {
	static Makai::Data::Value configBase() {
		Makai::Data::Value cfg;
		cfg["help"]	= false;
		cfg["type"]	= "get";
		cfg["echo"]	= false;
		cfg["flow"]	= false;
		return cfg;
	}

	static void translationBase(Makai::CLI::Parser::Translation& tl) {
		tl["H"]		= "help";
		tl["t"]		= "type";
		tl["E"]		= "echo";
		tl["F"]		= "flow";
	}

	using TokenType = Lexer::CStyle::TokenStream::Token::Type;

	FetchMain(Makai::CLI::Parser& cli): AMain(cli) {
		translationBase(cli.tl);
		baseArgs = configBase();
		showDialogOnError = false;
	}

	void helpMessage() {

	}

	void run(Makai::Data::Value const& args) override {
		if (args.fetch("help", false))
			return helpMessage();
		if (args["__args"].size() < 1)
			error("Missing target URL!");
		Makai::String data = Makai::IO::readAll().orElse("");
		if (args.fetch("echo", false))
			Makai::IO::writeLine("body:\n", data);
		Makai::Net::HTTP::Request req;
		auto const action = args["type"].getString().lower();
		if (action == "get")			req.type = decltype(req.type)::MN_HRT_GET;
		else if (action == "head")		req.type = decltype(req.type)::MN_HRT_HEAD;
		else if (action == "post")		req.type = decltype(req.type)::MN_HRT_POST;
		else if (action == "put")		req.type = decltype(req.type)::MN_HRT_PUT;
		else if (action == "patch")		req.type = decltype(req.type)::MN_HRT_PATCH;
		else if (action == "update")	req.type = decltype(req.type)::MN_HRT_UPDATE;
		else if (action == "delete")	req.type = decltype(req.type)::MN_HRT_DELETE;
		else error("Unsupported request type!");
		req.data = data;
		auto const resp = Makai::Net::HTTP::fetch(
			args["__args"][0].getString(),
			req
		);
		Makai::Data::Value rv;
		rv["status"] = Makai::enumcast(resp.status);
		rv["time"] = resp.time;
		rv["source"] = resp.source;
		rv["header"] = resp.header;
		rv["body"] = resp.content;
		Makai::IO::writeLine(args.fetch("flow", false) ? rv.toFLOWString("  ") : rv.toJSONString("  "));
	}
};

Makai_bindMain(FetchMain)
