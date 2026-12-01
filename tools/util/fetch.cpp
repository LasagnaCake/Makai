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
		return cfg;
	}

	static void translationBase(Makai::CLI::Parser::Translation& tl) {
		tl["H"]		= "help";
		tl["t"]		= "type";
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
		Makai::String buf;
		Makai::String data;
		buf.reserve(255, '\0');
		while (auto const sx = Makai::cin().tryRead(buf.data(), buf.size()))
			data += buf.sliced(0, sx.value());
		Makai::Net::HTTP::Request req;
		auto const action = args["action"].getString().lower();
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
		if (resp != decltype(resp.type)::MN_HRS_OK)
			error("Request failed with error [" + Makai::toString(Makai::enumcast(resp.type)) + "]!\n\n" + resp.content);
	}
};

Makai_bindMain(FetchMain)
