#ifndef CTL_EX_CLI_PARSER_H
#define CTL_EX_CLI_PARSER_H

#include "../../ctl/ctl.hpp"
#include "../data/value.hpp"

CTL_EX_NAMESPACE_BEGIN

namespace CLI {
	struct Parser {
		using Translation = Dictionary<String>;

		Translation tl;

		struct OptionStream {
			using Option = KeyValuePair<String, Data::Value>;

			constexpr OptionStream(usize const argc, ref<ref<char>> const argv):
				count(argc),
				args(argv),
				current(0) {}

			constexpr bool next() {
				return ++current < count;
			}

			constexpr Option value() {
				if (current >= count) return {};
				Option opt;
				opt.key = args[current];
				if (opt.key.size() < 2) return opt;
				if (opt.key.front() == '-') {
					if (isLowercaseChar(opt.key[1]) || opt.key[1] == '-') {
						opt.key = opt.key.substring(1 + (opt.key[1] == '-'));
						++current;
						if (current >= count)
							opt.value = Data::Value::undefined();
						else {
							auto const str = Data::Value::StringType(args[current]);
							if (str.isDecimal()) opt.value = toUInt64(args[current], 10);
							else if (str.isHex()) opt.value = toUInt64(args[current], 16);
							else opt.value = Data::Value::StringType(args[current]);
						}
					} else if (opt.key == "--") {
						StringList argx;
						while (current < count)
							argx.pushBack(args[current++]);
						opt.value = argx.toList<Data::Value>();
					} else if (opt.key.size() > 2 && opt.key[1] == '*') {
						++current;
						StringList argx;
						while (current < count) {
							if (args[current][0] == '-') break;
							argx.pushBack(args[current]);
							++current;
						}
						opt.key = opt.key.substring(2);
						opt.value = argx.toList<Data::Value>();
						--current;
					} else {
						opt.key = opt.key.substring(1);
						opt.value = true;
					}
				}
				return opt;
			}

		private:
			usize			count;
			ref<ref<char>>	args;
			usize			current;
		};

		constexpr Parser(OptionStream const& stream): stream(stream) {}

		constexpr Parser(usize const argc, ref<ref<char>> const argv): stream(argc, argv) {}

		constexpr Data::Value parse(Data::Value const& base = Data::Value::object()) {
			Data::Value result = base.isObject() ? base : Data::Value::object();
			if (!(result.contains("__args") && result["__args"].isArray()))
				result["__args"] = Data::Value::array();
			while (stream.next()) {
				auto [key, value] = stream.value();
				if (key.empty()) continue;
				while (tl.contains(key))
					key = tl[key];
				if (value.empty()) {
					auto& args = result["__args"];
					args[args.size()] = key;
				} else result[key] = value;
			}
			return result;
		}

	private:
		OptionStream stream;
	};
}

CTL_EX_NAMESPACE_END

#endif
