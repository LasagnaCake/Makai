#define MAKAILIB_MAIN_NO_POPUPS
#include <makai/makai.hpp>
#include <makai/main.hpp>

using namespace Makai;

constexpr auto const VER = FLOW::Version{1};

struct MashMain: AMain {
	inline static List<Thread> constantThreads;

	static FLOW::Value configBase() {
		FLOW::Value cfg;
		cfg["help"]	= false;
		cfg["step"]	= "init";
		return cfg;
	}

	static void translationBase(Makai::CLI::Parser::Translation& tl) {
		tl["H"]	= "help";
		tl["s"]	= "step";
	}

	void write(Makai::String const& str) const override {
		Makai::IO::write(str);
	}

	MashMain(Makai::CLI::Parser& cli): AMain(cli) {
		translationBase(cli.tl);
		baseArgs = configBase();
		showDialogOnError = false;
	}

	static Thread daemonize(Function<void()> const& fn) {
		Thread daemon;
		daemon.run(fn);
		constantThreads.pushBack(daemon);
		return daemon;
	}

	static void doRun(String const& path) {
		auto const fileName = path + "/ratd.config.flow";
		FLOW::Value runInfo;
		if (OS::FS::exists(fileName) && !OS::FS::isDirectory(fileName)) try {
			runInfo = Makai::File::getFLOW(fileName);
			if (!runInfo.isArray()) {
				logLine<LogLevel::LL_ERROR>("File '" + fileName + "' is malformed!");
				continue;
			}
		} catch (Error::FailedAction const& e) {
			logLine<LogLevel::LL_ERROR>("File '" + fileName + "' is malformed!");
			continue;
		} else {
			logLine<LogLevel::LL_ERROR>("File '" + fileName + "' does not exist or is not a file!");
			continue;
		}
		for (auto const& [name, entry]: runInfo.items()) {
			auto const now = DateTime::now();
			if (entry.contains("at")) {
				auto at = entry.fetch("at");
				if (at.isObject()) {
					if (at.hasString("weekday")) {
						auto const wd = at.fetchString("weekday").lower();
						if (wd.firstOf("mo") == 0)		at["weekday"] = 0;
						else if (wd.firstOf("tu") == 0)	at["weekday"] = 1;
						else if (wd.firstOf("we") == 0)	at["weekday"] = 2;
						else if (wd.firstOf("th") == 0)	at["weekday"] = 3;
						else if (wd.firstOf("fr") == 0)	at["weekday"] = 4;
						else if (wd.firstOf("sa") == 0)	at["weekday"] = 5;
						else if (wd.firstOf("su") == 0)	at["weekday"] = 6;
						else {
							logLine<LogLevel::LL_ERROR>(path + " -> Invalid weekday '" + at["weekday"].getString() + "'!");
							continue;
						}
					}
					if (at.hasString("M")) {
						auto const wd = at.fetchString("M").lower();
						if (wd.firstOf("jan") == 0)			at["M"] = 0;
						else if (wd.firstOf("feb") == 0)	at["M"] = 1;
						else if (wd.firstOf("mar") == 0)	at["M"] = 2;
						else if (wd.firstOf("apr") == 0)	at["M"] = 3;
						else if (wd.firstOf("may") == 0)	at["M"] = 4;
						else if (wd.firstOf("jun") == 0)	at["M"] = 5;
						else if (wd.firstOf("jul") == 0)	at["M"] = 6;
						else if (wd.firstOf("aug") == 0)	at["M"] = 7;
						else if (wd.firstOf("sep") == 0)	at["M"] = 8;
						else if (wd.firstOf("oct") == 0)	at["M"] = 9;
						else if (wd.firstOf("nov") == 0)	at["M"] = 10;
						else if (wd.firstOf("dec") == 0)	at["M"] = 11;
						else {
							logLine<LogLevel::LL_ERROR>(path + " -> Invalid month '" + at["M"].getString() + "'!");
							continue;
						}
					}
					if (at.contains("s") && now.second() != at.fetch("s", 0))				continue;
					if (at.contains("m") && now.minute() != at.fetch("m", 0))				continue;
					if (at.contains("h") && now.hour() != at.fetch("h", 0))					continue;
					if (at.contains("D") && now.day() != at.fetch("D", 0))					continue;
					if (at.contains("weekday") && now.weekday() != at.fetch("weekday", 0))	continue;
					if (at.contains("W") && now.week() != at.fetch("W", 0))					continue;
					if (at.contains("M") && now.month() != at.fetch("M", 0))				continue;
					if (at.contains("Y") && now.year() != at.fetch("Y", 0))					continue;
				} else if (at.isString()) {
					auto special = at.getString();
					if (special == "never") continue;
					else if (special == "minute") {
						if (now.second() != 0) continue;
					} else if (special == "hour") {
						if (now.hoursec() != 0) continue;
					} else if (special == "day") {
						if (now.daysec() != 0) continue;
					} else if (special == "week") {
						if (now.daysec() != 0 && now.weekday() != 0) continue;
					} else if (special == "month") {
						if (now.daysec() != 0 && now.day() != 0) continue;
					} else if (special == "year") {
						if (now.daysec() != 0 && now.yearday() != 0) continue;
					} else if (!(special == "second" || special == "always" || special == "*")) {
						logLine<LogLevel::LL_ERROR>(path + " -> Parameter [at] has invalid setting '" + special + "'!");
						continue;
					}
				} else {
					logLine<LogLevel::LL_ERROR>(path + " -> Parameter [at] is invalid!");
					continue;
				}
			} else if (!(now.hour() == 3 && now.minute() == 33 && now.second() == 33))
				continue;
			if (!entry.hasString("cmd"))
				logLine<LogLevel::LL_ERROR>(path + " -> Entry '" + name + "' is missing a command!");
			auto const cmd = entry["cmd"].getString();
			StringList args;
			if (entry.hasArray("args"))
				args = StringList::from("--step", "run", "--").appendBack(
					entry["args"].getArray().toList<String>(asMemberCall(FLOW::Value::asFLOWString))
				);
			args.reverse();
			args.appendBack(StringList::from(cmd, "--cmd"));
			if (entry.hasString("dir"))
				args.appendBack(StringList::from(entry.fetchString("dir", path), "--dir"));
			args.reverse();
			try {
				launchAsync(OS::FS::myPlace() + "/dam/ratd.dam", path, args);
			} catch (...) {
				logLine<LogLevel::LL_ERROR>(path + " -> Entry '" + name + "' could not be invoked!");
				continue;
			}
		}
	}

	static void doServe(StringList services) {
		List<AtomicCell<Thread>> tempStore;
		auto const servc = Makai::OS::FS::myPlace() + "/config/ratd.flow";
		if (Makai::OS::FS::exists(servc) && !Makai::OS::FS::isDirectory(servc)) {
			auto const ifile = Makai::File::getFLOW(servc);
			if (ifile.hasArray("services"))
				services = ifile
					.fetchArray("services")
					.toList<String>(asMemberCall(FLOW::Value::asFLOWString))
					.appendBack(services)
				;
		}
		for (auto const& service: services)
			OS::runAsync(OS::FS::myPlace() + "/dam/ratd.dam", OS::FS::myPlace(), StringList::from("--step", "serve", "--path", service));
	}

	void run(FLOW::Value const& args) override {
		auto const step = args.fetch("step", "");
		if (step == "init") {
			auto dconf = args["ratd"].getArray().toList<String>(asMemberCall(FLOW::Value::asFLOWString));
			daemonize(
				[dconf = copy(dconf)] {
					while (true) {
						auto const past = OS::Time::now();
						doServe(dconf);
						if (delta < 1000) Thread::wait(1000 - delta);
					}
				}
			);
			while (true) {Thread::wait(0xFFFF);}
		} else if (step == "serve") {
			auto service = args.fetchString("path");
			doRun(service);
		} else if (step == "run") {
			try {
				launchAsync(
					args.fetch<String>("cmd", ""),
					path.fetch<String>("dir", OS::FS::yourPlace()),
					args["--"]
						.getArray()
						.toList<String>([] (auto const& e) {
							return e.isString() ? e.getString() : e.toString();
						})
				);
			} catch (...) {
				logLine<LogLevel::LL_ERROR>("Service '" + service + "' could not be invoked!");
			}
		} else logLine<LogLevel::LL_CATASTROPHIC>("Invalid step '" + step + "'!");
	}
};

Makai_bindMain(MashMain)
