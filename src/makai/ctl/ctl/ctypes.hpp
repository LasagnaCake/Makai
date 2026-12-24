#ifndef CTL_EXTENDED_TYPES_H
#define CTL_EXTENDED_TYPES_H

#include "meta/if.hpp"
#include "meta/empty.hpp"

#if		__INTPTR_MAX__ == __INT64_MAX__
/// @brief CPU architecture.
#define CPU_ARCH (64)
CTL_BUILD_INFO("OS is on [64-Bit Architecture]")
#elif	__INTPTR_MAX__ == __INT32_MAX__
/// @brief CPU architecture.
#define CPU_ARCH (32)
CTL_BUILD_INFO("OS is on [32-Bit Architecture]")
#elif	__INTPTR_MAX__ == __INT16_MAX__
/// @brief CPU architecture.
#define CPU_ARCH (16)
CTL_BUILD_INFO("OS is on [16-Bit Architecture]")
#else
/// @brief CPU architecture.
#define CPU_ARCH (8)
CTL_BUILD_INFO("OS is on [8-Bit Architecture]")
#endif

#if defined(_M_X64) || defined(__amd64__) || defined(_M_X86) || defined(__i386__)
#define X86
#endif
#if (_WIN32 || _WIN64 || __WIN32__ || __WIN64__)
#define X86
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
#define ARM
#endif

/// @brief 8-bit signed integer.
typedef signed char			int8;
/// @brief 16-bit signed integer.
typedef signed short		int16;
/// @brief 32-bit signed integer.
using int32 = CTL::Meta::If<(CTL_TARGET_OS == CTL_OS_WINDOWS), long, int>;
/// @brief 64-bit signed integer.
using int64 = CTL::Meta::If<(CTL_TARGET_OS == CTL_OS_WINDOWS), long long, long>;
#if		CPU_ARCH == 64
/// @brief Signed integer of maximum architecture size.
typedef	int64				intmax;
#elif	CPU_ARCH == 32
/// @brief Signed integer of maximum architecture size.
typedef	int32				intmax;
#elif	CPU_ARCH == 16
/// @brief Signed integer of maximum architecture size.
typedef	int16				intmax;
#else
/// @brief Signed integer of maximum architecture size.
typedef	int8				intmax;
#endif

/// @brief 8-bit unsigned integer.
typedef unsigned char		uint8;
/// @brief 16-bit unsigned integer.
typedef unsigned short		uint16;
/// @brief 32-bit unsigned integer.
using uint32 = CTL::Meta::If<(CTL_TARGET_OS == CTL_OS_WINDOWS), unsigned long, unsigned int>;
/// @brief 64-bit unsigned integer.
using uint64 = CTL::Meta::If<(CTL_TARGET_OS == CTL_OS_WINDOWS), unsigned long long, unsigned long>;
#if		CPU_ARCH == 64
/// @brief Unsigned integer of maximum architecture size.
typedef	uint64				uintmax;
#elif	CPU_ARCH == 32
/// @brief Unsigned integer of maximum architecture size.
typedef	uint32				uintmax;
#elif	CPU_ARCH == 16
/// @brief Unsigned integer of maximum architecture size.
typedef	uint16				uintmax;
#else
/// @brief Unsigned integer of maximum architecture size.
typedef	uint8				uintmax;
#endif

/// @brief 32-bit floating point number.
typedef float				float32;
/// @brief 64-bit floating point number.
typedef double				float64;
/// @brief 128-bit floating point number.
typedef long double			float128;
#if		CPU_ARCH == 64
/// @brief Floating point number of maximum architecture size.
typedef	float64				floatmax;
#else
/// @brief Floating point number of maximum architecture size.
typedef	float32				floatmax;
#endif

/// @brief Quadruple-precision floating point number.
typedef float128	ldouble;

/// @brief Wide character.
typedef wchar_t	wchar;
/// @brief UTF-8 character.
typedef uint8	u8char;
/// @brief UTF-16 character.
typedef uint16	u16char;
/// @brief UTF-32 character.
typedef uint32	u32char;

/// @brief Signed byte.
typedef int8	sbyte;
/// @brief Unsigned byte.
typedef uint8	ubyte;
/// @brief Signed word.
typedef int16	sword;
/// @brief Unsigned word.
typedef uint16	uword;
/// @brief Unsigned dobule-length word.
typedef uint32	udword;
/// @brief Unsigned quadruple-length word.
typedef uint64	uqword;

/// @brief Byte.
typedef ubyte	byte;
/// @brief Word.
typedef uword	word;
/// @brief Double-length word.
typedef udword	dword;
/// @brief Quadruple-length word.
typedef uqword	qword;

#if CPU_ARCH == 64
/// @brief Unsigned size type.
typedef uint64	usize;
/// @brief Signed size type.
typedef int64	ssize;
#elif CPU_ARCH == 32
/// @brief Unsigned size type.
typedef uint32	usize;
/// @brief Signed size type.
typedef int32	ssize;
#elif CPU_ARCH == 16
/// @brief Unsigned size type.
typedef uint16	usize;
/// @brief Signed size type.
typedef int16	ssize;
#elif CPU_ARCH == 8
/// @brief Unsigned size type.
typedef uint8	usize;
/// @brief Signed size type.
typedef int8	ssize;
#else
#error "Please use a normal computer."
#endif

typedef uint64 litsize;

typedef unsigned long long	litint;
typedef long double			litfloat;

typedef unsigned int uint;

#if CPU_ARCH == 64
/// @brief Signed 128-bit integer.
typedef __int128_t	int128;
typedef int128		i128;

/// @brief Unsigned 128-bit integer.
typedef __uint128_t	uint128;
typedef uint128		u128;
#endif

/// @brief Generic pointer.
typedef void*		pointer;

/// @brief "C-style" string.
typedef char const*		cstring;
/// @brief "C-style" wide string.
typedef wchar const*	cwstring;
/// @brief "C-style" UTF-8 string.
typedef u8char const*	u8cstring;
/// @brief "C-style" UTF-16 string.
typedef u16char const*	u16cstring;
/// @brief "C-style" UTF-32 string.
typedef u32char const*	u32cstring;

/// @brief Null type.
typedef decltype(nullptr) nulltype;

/// @brief Type identity. Decays to `T`.
/// @tparam T Type.
/// @note Used so certain types, like const references to C-style arrays, become valid declarations.
/// @example As<int[32]> const& a; // Instead of: int (const& a)[32].
template<class T>
using As = T;

/// @brief Syntatic sugar for `T*`.
/// @tparam T Pointed type.
template<class T>
using ptr = T*;

/// @brief
///		Syntatic sugar for `T*`.
///		Hints to the programmer that the value is owned.
///
///		- If field/parameter, then it takes ownership of the data pointed to.
///
///		- If return value, then the caller takes ownership of the data pointed to.
/// @tparam T Pointed type.
template<class T>
using owner = ptr<T>;

/// @brief
///		Syntatic sugar for `T*`.
///		Hints to the programmer that the value is not owned.
///
///		- If field/parameter, then it does not take ownership of the data pointed to.
///
///		- If return value, then the caller does not take ownership of the data pointed to.
/// @tparam T Pointed type.
template<class T>
using ref = ptr<T>;

/// @brief
///		Syntatic sugar for `T const*`.
///		Hints to the programmer that the value is not owned AND is constant.
///
///		- If field/parameter, then it does not take ownership of the data pointed to.
///
///		- If return value, then the caller does not take ownership of the data pointed to.
/// @tparam T Pointed type.
template<class T>
using cref = ptr<T const>;

/// @brief Syntatic sugar for `T const&`. Indicates a variable is a read-only reference.
template<class T> using in		= T const&;
/// @brief Syntatic sugar for `T&`. Indicates a variable is a reference that can be read from, and written to.
template<class T> using inout	= T&;

/// @brief Syntatic sugar for a static C array `T[N]`.
template <class T, usize N> using carr	= As<T[N]>;

/// @brief Syntatic sugar for a dynamic C array `T[]`.
template <class T> using dcarr	= As<T[]>;

using i8 =		int8;
using i16 =		int16;
using i32 =		int32;
using i64 =		int64;
using imax =	intmax;
using u8 =		uint8;
using u16 =		uint16;
using u32 =		uint32;
using u64 =		uint64;
using umax =	uintmax;
using f32 =		float32;
using f64 =		float64;
using f128 =	float128;

template <usize N> using scstring	= carr<char const, N>;
template <usize N> using scwstring	= carr<wchar const, N>;
template <usize N> using su8cstring	= carr<u8char const, N>;

using dcstring		= dcarr<char const>;
using dcwstring		= dcarr<wchar const>;
using du8cstring	= dcarr<u8char const>;

/// @brief Null value. Syntatic sugar for `nullptr`.
constexpr nulltype const null{};

#endif // CTL_EXTENDED_TYPES_H
