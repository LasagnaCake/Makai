#ifndef CTL_IO_FORMAT_H
#define CTL_IO_FORMAT_H

#include "../namespace.hpp"
#include "../container/strings/strings.hpp"
#include "../algorithm/strconv.hpp"
#include "../typetraits/enum.hpp"

#ifdef CTL_ON_WINDOWS
#include <conio.h>
#endif

CTL_NAMESPACE_BEGIN

namespace ANSI {
	struct [[CTL_FLAG_STRUCT(uint32)]] Code {
		enum class Format: uint32 {
			ACF_NONE		= 0,
			ACF_BOLD		= 1 << 0,
			ACF_DIM			= 1 << 1,
			ACF_ITALIC		= 1 << 2,
			ACF_UNDERLINE	= 1 << 3,
			ACF_BLINK		= 1 << 4,
			ACF_FLASH		= 1 << 5,
			ACF_INVERT		= 1 << 6,
			ACF_HIDE		= 1 << 7,
			ACF_STRIKE		= 1 << 8
		};

		enum class Font: uint32 {
			ACF_DEFAULT_FONT,
			ACF_ALT_FONT_0,
			ACF_ALT_FONT_1,
			ACF_ALT_FONT_2,
			ACF_ALT_FONT_3,
			ACF_ALT_FONT_4,
			ACF_ALT_FONT_5,
			ACF_ALT_FONT_6,
			ACF_ALT_FONT_7,
			ACF_ALT_FONT_8,
			ACF_ALT_GOTHIC_FONT,
		};

		enum class Color: uint32 {
			ACC_BLACK,
			ACC_RED,
			ACC_GREEN,
			ACC_YELLOW,
			ACC_BLUE,
			ACC_MAGENTA,
			ACC_CYAN,
			ACC_WHITE,
			ACC_LIGHT_BLACK,
			ACC_LIGHT_RED,
			ACC_LIGHT_GREEN,
			ACC_LIGHT_YELLOW,
			ACC_LIGHT_BLUE,
			ACC_LIGHT_MAGENTA,
			ACC_LIGHT_CYAN,
			ACC_LIGHT_WHITE,
		};

		Format	format:	9	= Format::ACF_NONE;
		Font	font:	4	= Font::ACF_DEFAULT_FONT;
		Color	text:	4	= Color::ACC_WHITE;
		Color	bg:		4	= Color::ACC_BLACK;
		uint32: 0;

		constexpr String toString() const {
			String out = "\033[0;";
			auto fmt = enumcast(format);
			usize code = 1;
			if (fmt) do {
				if (fmt & 1) out += ::CTL::toString(code) + ";";
				++code;
			} while (fmt >> 1);
			out += "38;";
			auto color = enumcast(text) + 30;
			if (color > 37) color += 53;
			out += ::CTL::toString(color, ";");
			out += "38;";
			color = enumcast(bg) + 40;
			if (color > 47) color += 53;
			out += ::CTL::toString(color, ";");
			return out + "m";
		}

		constexpr String operator*() const {
			return toString();
		}

		constexpr String operator()() const {
			return toString();
		}
	};

	constexpr Code::Format operator|(Code::Format const a, Code::Format const b) {
		return static_cast<Code::Format>(enumcast(a) | enumcast(b));
	}

	constexpr Code::Format operator&(Code::Format const a, Code::Format const b) {
		return static_cast<Code::Format>(enumcast(a) & enumcast(b));
	}

	constexpr Code::Format operator~(Code::Format const a) {
		return static_cast<Code::Format>(~enumcast(a));
	}

	constexpr Code const NONE = Code{};

	constexpr Code const BOLD		= Code{.format = Code::Format::ACF_BOLD			};
	constexpr Code const BLINK		= Code{.format = Code::Format::ACF_BLINK		};

	constexpr Code const BLACK		= Code{.text = Code::Color::ACC_BLACK			};
	constexpr Code const RED		= Code{.text = Code::Color::ACC_LIGHT_RED		};
	constexpr Code const GREEN		= Code{.text = Code::Color::ACC_LIGHT_GREEN		};
	constexpr Code const YELLOW		= Code{.text = Code::Color::ACC_LIGHT_YELLOW	};
	constexpr Code const BLUE		= Code{.text = Code::Color::ACC_LIGHT_BLUE		};
	constexpr Code const MAGENTA	= Code{.text = Code::Color::ACC_LIGHT_MAGENTA	};

	constexpr Code const BG_BLACK	= Code{.bg = Code::Color::ACC_BLACK				};
	constexpr Code const BG_RED		= Code{.bg = Code::Color::ACC_LIGHT_RED			};
	constexpr Code const BG_GREEN	= Code{.bg = Code::Color::ACC_LIGHT_GREEN		};
	constexpr Code const BG_YELLOW	= Code{.bg = Code::Color::ACC_LIGHT_YELLOW		};
	constexpr Code const BG_BLUE	= Code{.bg = Code::Color::ACC_LIGHT_BLUE		};
	constexpr Code const BG_MAGENTA	= Code{.bg = Code::Color::ACC_LIGHT_MAGENTA		};

	constexpr Code const UH_OH = Code{
		.format	= Code::Format::ACF_BOLD | Code::Format::ACF_BLINK,
		.text	= Code::Color::ACC_BLACK,
		.bg		= Code::Color::ACC_LIGHT_RED
	};

	constexpr String format(String const& str, Code const& code) {
		return code() + str + *NONE;
	}

	template <Code C>
	constexpr String format(String const& str) {
		return format(str, C);
	}

	constexpr String go(usize const x, usize const y) {
		return toString("\033", y, ";", x, "H");
	}

	constexpr String move(ssize const x, ssize const y) {
		return toString("\033[", (y < 0 ? -y : y), y < 0 ? "A" : "B", "\033[", (x < 0 ? -x : x), x < 0 ? "D" : "C");
	}

	constexpr String clear() {
		#ifdef CTL_ON_WINDOWS
		return "\033[H\033[J";
		#else
		return "\e[1;1H\e[2J";
		#endif
	}
}

CTL_NAMESPACE_END

#endif
