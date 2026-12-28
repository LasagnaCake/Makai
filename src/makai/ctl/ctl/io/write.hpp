#ifndef CTL_IO_WRITE_H
#define CTL_IO_WRITE_H

#include "logger.hpp"
#include "ansi.hpp"

CTL_NAMESPACE_BEGIN

namespace IO {
	template <class... TArgs>	inline void	write(TArgs const&... args)		{(Logger::console().write(toString(args)), ...);	}
	template <class... TArgs>	inline void	writeLine(TArgs const&... args)	{write(args..., "\n");								}

	constexpr auto const NEWLINE = "\n";
}

#ifdef CTL_CONSOLE_OUT
/// @brief Prints to the output stream.
#define DEBUG(...)			CTL::IO::write(__VA_ARGS__)
/// @brief Prints to the output stream, followed by a new line.
#define DEBUGLN(...)		CTL::IO::writeLine(__VA_ARGS__)
#else
/// @brief Does nothing. Only enabled when the `CTL_CONSOLE_OUT` macro is set.
#define DEBUG(...)
/// @brief Does nothing. Only enabled when the `CTL_CONSOLE_OUT` macro is set.
#define DEBUGLN(...)
#endif // CTL_CONSOLE_OUT

CTL_NAMESPACE_END

#endif
