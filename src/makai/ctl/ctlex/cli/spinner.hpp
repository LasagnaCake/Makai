#ifndef CTL_EX_CLI_SPINNER_H
#define CTL_EX_CLI_SPINNER_H

#include "../../ctl/ctl.hpp"

CTL_EX_NAMESPACE_BEGIN

namespace CLI {
	struct Spinner {
		StringList	anim;
		String		end;
		ssize		pos			= 0;
		usize		now			= 0;

		constexpr bool next() {
			if (anim.empty()) return false;
			now = ((now + 1) % anim.size());
			return true;
		}

		Nullable<String> current(bool sameLine = false) {
			if (anim.empty()) return null;
			if (li < 0) li = 0;
			if (pos < 0) {
				static String str = String(256);
				auto const cl = cout().tryReadUntil('\n', str.data(), str.size(), 256);
				return "\b\b" + anim[now];
			}
			else if (pos == 0)	return ANSI::move(0, 0) + anim[now];
			else				return ANSI::move(0, pos) + anim[now];
		}

		String operator() {
			return (next(), current().orElse(end));
		}

		constexpr String
	};

	struct MultiSpinner {
		List<Spinner> spinners;

		String display() {
			String out;
			out += ANSI::move(-spinners.size(), 0) + "\r";
			for (auto& spinner: spinners)
				out += spinner() + "\n";
			return out;
		}

		String operator() {
			return display();
		}
	};
}

CTL_EX_NAMESPACE_END

#endif
