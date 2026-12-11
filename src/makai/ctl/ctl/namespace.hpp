#ifndef CTL_NAMESPACE_H
#define CTL_NAMESPACE_H

#if (__cplusplus < 202002L)
#error "This library expects at least C++20!"
#endif

#if (defined(__GNUC__) && __GNUC__ < 13)
#error "This library expects at least GCC-13!"
#endif

#define CTL_MACRO_STRFY_(X) #X
#define CTL_MACRO_STRFY(X) CTL_MACRO_STRFY_(X)

#define CTL_DIAGBLOCK_BEGIN _Pragma("GCC diagnostic push")
#define CTL_DIAGBLOCK_END _Pragma("GCC diagnostic pop")

#define CTL_DIAGBLOCK_IGNORE(X) _Pragma(CTL_MACRO_STRFY(GCC diagnostic ignored X))

#define CTL_DIAGBLOCK_IGNORE_SWITCH CTL_DIAGBLOCK_IGNORE("-Wswitch")
#define CTL_DIAGBLOCK_IGNORE_SUBOBJECTS CTL_DIAGBLOCK_IGNORE("-Wsubobject-linkage")
#define CTL_DIAGBLOCK_IGNORE_MISALIGNMENT CTL_DIAGBLOCK_IGNORE("-Wpacked-not-aligned")

#ifdef CTL_PRINT_BUILD_INFO
#define CTL_BUILD_INFO(X) CTL_WARNING(X)
#else
#define CTL_BUILD_INFO(X)
#endif

/// @brief CTL core namespace.
#define CTL_NAMESPACE_BEGIN	namespace CTL {
/// @brief CTL core namespace.
#define CTL_NAMESPACE_END	}

#define CTL_CXX_UNKNOWN (0)
#define CTL_CXX_GCC (1)
#define CTL_CXX_CLANG (2)
#define CTL_CXX_MSVC (2)

#ifdef __clang__
#define CTL_WARNING(X) _Pragma(CTL_MACRO_STRFY(Clang warning X))
#define CTL_TARGET_COMPILER (CTL_CXX_CLANG)
#define CTL_ON_CLANG (1)
CTL_BUILD_INFO("Compiling on [Clang]")
#else
#ifdef __GNUC__
#define CTL_WARNING(X) _Pragma(CTL_MACRO_STRFY(GCC warning X))
#define CTL_TARGET_COMPILER (CTL_CXX_GCC)
#define CTL_ON_GCC (1)
CTL_BUILD_INFO("Compiling on [GCC]")
#else
#define CTL_TARGET_COMPILER (CTL_CXX_MSVC)
#define CTL_ON_MSVC (1)

#define CTL_WARNING(X) _Pragma(CTL_MACRO_STRFY(warning C0000 X))
CTL_BUILD_INFO("Compiling on [MSVC] (ew)")
#error "MSVC is not supported! Please use GCC or Clang!"
#endif
#endif

#ifndef CTL_TARGET_COMPILER
#error "Unsupported compiler!"
#endif

#define CTL_OS_UNKNOWN (0)
#define CTL_OS_WINDOWS (1)
#define CTL_OS_UNIX (2)

#if (_WIN32 || _WIN64 || __WIN32__ || __WIN64__) && !defined(CTL_NO_WINDOWS_PLEASE)
#define CTL_TARGET_OS (CTL_OS_WINDOWS)
#define CTL_ON_WINDOWS (1)
CTL_BUILD_INFO("OS is [Windows]")
#else
#define CTL_TARGET_OS (CTL_OS_UNIX)
#define CTL_ON_UNIX (1)
CTL_BUILD_INFO("OS is [Linux]")
#endif

#define CTL_ARCH_UNKNOWN (0)
#define CTL_ARCH_X86 (1)
#define CTL_ARCH_ARM (2)

#if defined(_M_X64) || defined(__amd64__) || defined(_M_X86) || defined(__i386__)
#define CTL_TARGET_ARCH (CTL_ARCH_X86)
#define CTL_ON_X86 (1)
CTL_BUILD_INFO("OS is on [X86]")
#endif
#if (_WIN32 || _WIN64 || __WIN32__ || __WIN64__)
#define CTL_TARGET_ARCH (CTL_ARCH_X86)
#define CTL_ON_X86 (1)
CTL_BUILD_INFO("OS is on [X86]")
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
#define CTL_TARGET_ARCH (CTL_ARCH_ARM)
#define CTL_ON_ARM (1)
CTL_BUILD_INFO("OS is on [ARM]")
#endif

#ifndef CTL_TARGET_ARCH
#error "Unsupported architecture!"
#endif

#define CTL_ORDER_UNKNOWN (0)
#define CTL_ORDER_LE (1)
#define CTL_ORDER_BE (2)

#if (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
#define CTL_TARGET_ORDER (CTL_ORDER_LE)
#define CTL_ON_LE (1)
CTL_BUILD_INFO("OS is on [Little Endian]")
#elif (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#define CTL_TARGET_ORDER (CTL_ORDER_BE)
#define CTL_ON_BE (1)
CTL_BUILD_INFO("OS is on [Big Endian]")
#else
#error "Unsupported byte order!"
#endif

#ifdef CTL_ON_WINDOWS
// This is called the "SHUT UP, WINSOCK2" strategy
#include <winsock2.h>
#include <windows.h>
#endif

#if CTL_ON_WINDOWS
#define CTL_DYNEXPORT __declspec(dllexport)
#define CTL_DYNIMPORT __declspec(dllimport)
#define CTL_PACKED_STRUCT gnu::packed//, gnu::gcc_struct
#define CTL_FLAG_STRUCT(T) CTL_PACKED_STRUCT, gnu::aligned(1)
#define CTL_FLAG_STRUCT_END(T)
#elif CTL_ON_UNIX
#define CTL_DYNEXPORT __attribute__((visibility("default")))
#define CTL_DYNIMPORT
#define CTL_PACKED_STRUCT gnu::packed, gnu::aligned(1)
#define CTL_FLAG_STRUCT(T) CTL_PACKED_STRUCT
#define CTL_FLAG_STRUCT_END(T) T: 0
#else
#define CTL_DYNEXPORT
#define CTL_DYNIMPORT
CTL_WARNING("What system is this?")
#endif

#define CTL_DO_NOT_INLINE asm("")

#ifdef CTL_BUILD_MODE
#define CTL_DYNCALL CTL_DYNEXPORT
#else
#define CTL_DYNCALL CTL_DYNIMPORT
#endif

#define CTL_CDECL extern "C"

#ifdef CTL_ON_CLANG
#define CTL_UNAVAILABLE(REASON) clang::unavailable(REASON)
#else
#define CTL_UNAVAILABLE(REASON)  gnu::unavailable(REASON)
#endif

/// @brief Core library.
namespace CTL {
}

CTL_NAMESPACE_BEGIN

enum class OperatingSystem {
	OS_WINDOWS = CTL_OS_WINDOWS,
	OS_UNIX = CTL_OS_UNIX
};

enum class Compiler {
	CXX_GCC = CTL_CXX_GCC,
	CXX_CLANG = CTL_CXX_CLANG,
	CXX_MSVC = CTL_CXX_MSVC
};

/// @brief Target operating system.
constexpr auto const TARGET_OS =
	#if (CTL_TARGET_OS == CTL_OS_WINDOWS)
	OperatingSystem::OS_WINDOWS
	#else
	OperatingSystem::OS_UNIX
	#endif
;

/// @brief Target compiler.
constexpr auto const TARGET_CXX =
	#if (CTL_TARGET_COMPILER == CTL_CXX_GCC)
	Compiler::CXX_GCC
	#else
	#if (CTL_TARGET_COMPILER == CTL_CXX_CLANG)
	Compiler::CXX_CLANG
	#else
	Compiler::CXX_MSVC
	#endif
	#endif
;

/// @brief Core library.
namespace CTL = ::CTL;

CTL_NAMESPACE_END

#ifdef CTL_ON_MSVC
#error "MSVC is not supported! Please use GCC or Clang!"
#endif

#ifdef CTL_DEVMODE_DEBUG
#include <iostream>
#define CTL_DEVMODE_FN_BEGIN		std::cout << "<" <<  __builtin_FUNCTION() << ">\n"
#define CTL_DEVMODE_FN_END			std::cout << "</" <<  __builtin_FUNCTION() << ">\n"
#define CTL_DEVMODE_OUT(CONTENT)	std::cout << CONTENT
namespace CTL::_Devmode {
	struct Scope {
		const char* const fname;
		Scope(const char* fname): fname(fname) {CTL_DEVMODE_OUT("<" <<  fname << ">\n");}
		~Scope() {CTL_DEVMODE_OUT("</" << fname << ">\n");}
	};
}
#define CTL_DEVMODE_FN_DECL			auto const _SCOPE = ::CTL::_Devmode::Scope(__builtin_FUNCTION())
#else
#define CTL_DEVMODE_FN_DECL
#define CTL_DEVMODE_FN_BEGIN
#define CTL_DEVMODE_FN_END
#define CTL_DEVMODE_OUT(CONTENT)
#endif

#endif // CTL_NAMESPACE_H
