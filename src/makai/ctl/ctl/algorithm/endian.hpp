#ifndef CTL_ALGORITHM_ENDIAN_H
#define CTL_ALGORITHM_ENDIAN_H

#include "../namespace.hpp"
#include "../order.hpp"
#include "../typetraits/traits.hpp"
#include "../meta/if.hpp"
#include "../os/endian.hpp"
#include "swap.hpp"

CTL_NAMESPACE_BEGIN;

template <Type::Integer T>
constexpr T endianSwap(T const val) {
	if (inCompileTime()) {
		T out = 0;
		for (usize i = 0; i < sizeof(T); ++i)
			out |= ((val >> (sizeof(T) - i - 1)) & 0xFF) << i;
		return out;
	} else {
		T out = val;
		ref<byte> bytes = (ref<byte>)&out;
		for (usize i = 0; i < sizeof(T) / 2; ++i)
			swap(bytes[i], bytes[sizeof(T) - i - 1]);
		return out;
	}
}

template <Type::Integer T>
constexpr T toLittleEndian(T const val) {
	if constexpr (OS::isLittleEndian()) return val;
	else return endianSwap(val);
}

template <Type::Integer T>
constexpr T toBigEndian(T const val) {
	if constexpr (OS::isBigEndian()) return val;
	else return endianSwap(val);
}

template <Type::Integer T, bool LE>
constexpr T toOSEndian(T const val) {
	if constexpr (OS::isLittleEndian() != LE)
		return endianSwap(val);
	else return val;
}

template <Type::Integer T, bool LE>
struct [[CTL_PACKED_STRUCT]] Endian: Ordered {
	constexpr Endian(): val(0) {}

	constexpr Endian(T const val): val(convert(val))	{										}
	constexpr Endian& operator=(T const newVal)			{val = convert(newVal); return *this;	}

	template <class T2, bool LE2>
	constexpr Endian(Endian<T2, LE2> const val): Endian(val.value())	{												}
	template <class T2, bool LE2>
	constexpr Endian& operator=(Endian<T2, LE2> const newVal)			{val = convert(newVal.value()); return *this;	}

	constexpr T value() const	{return convert(val);	}
	constexpr T id() const		{return val;			}

	constexpr operator T() const {return value();}

	constexpr T operator+(T const other) const {return value() + other;}
	constexpr T operator-(T const other) const {return value() - other;}
	constexpr T operator*(T const other) const {return value() * other;}
	constexpr T operator/(T const other) const {return value() / other;}
	constexpr T operator%(T const other) const {return value() % other;}
	constexpr T operator^(T const other) const {return value() ^ other;}
	constexpr T operator&(T const other) const {return value() & other;}
	constexpr T operator|(T const other) const {return value() | other;}

	constexpr Endian& operator+=(T const other) {val = operator+(other); return *this;}
	constexpr Endian& operator-=(T const other) {val = operator-(other); return *this;}
	constexpr Endian& operator*=(T const other) {val = operator*(other); return *this;}
	constexpr Endian& operator/=(T const other) {val = operator/(other); return *this;}
	constexpr Endian& operator%=(T const other) {val = operator&(other); return *this;}
	constexpr Endian& operator^=(T const other) {val = operator^(other); return *this;}
	constexpr Endian& operator&=(T const other) {val = operator&(other); return *this;}
	constexpr Endian& operator|=(T const other) {val = operator|(other); return *this;}

	constexpr Endian& operator++()		{val = convert(value() + 1); return *this;							}
	constexpr Endian operator++(int)	{auto const prev = *this; val = convert(value() + 1); return prev;	}

	constexpr Endian& operator--()		{val = convert(value() - 1); return *this;							}
	constexpr Endian operator--(int)	{auto const prev = *this; val = convert(value() - 1); return prev;	}

	constexpr Endian operator+() const	{return *this;				}
	constexpr Endian operator-() const	{return convert(-value());	}

	constexpr bool operator==(T const other) const			{return value() == other;	}
	constexpr OrderType operator<=>(T const other) const	{return value() <=> other;	}

	template <class T2, bool LE2>
	constexpr bool operator==(Endian<T2, LE2> const other) const		{return value() == other.value();	}
	template <class T2, bool LE2>
	constexpr OrderType operator<=>(Endian<T2, LE2> const other) const	{return value() <=> other.value();	}

	constexpr static T convert(T const val) {
		return toOSEndian<T, LE>(val);
	}

private:
	T val;
};

template <Type::Integer T> using LittleEndian	= Endian<T, true>;
template <Type::Integer T> using BigEndian		= Endian<T, false>;

CTL_NAMESPACE_END;

using uint8be = u8;
using uint8le = u8;
using uint16be = CTL::Meta::If<CTL::OS::isBigEndian(), u16, CTL::BigEndian<u16>>;
using uint16le = CTL::Meta::If<CTL::OS::isLittleEndian(), u16, CTL::LittleEndian<u16>>;
using uint32be = CTL::Meta::If<CTL::OS::isBigEndian(), u32, CTL::BigEndian<u32>>;
using uint32le = CTL::Meta::If<CTL::OS::isLittleEndian(), u32, CTL::LittleEndian<u32>>;
using uint64be = CTL::Meta::If<CTL::OS::isBigEndian(), u64, CTL::BigEndian<u64>>;
using uint64le = CTL::Meta::If<CTL::OS::isLittleEndian(), u64, CTL::LittleEndian<u64>>;

using int8be = i8;
using int8le = i8;
using int16be = CTL::Meta::If<CTL::OS::isBigEndian(), i16, CTL::BigEndian<i16>>;
using int16le = CTL::Meta::If<CTL::OS::isLittleEndian(), i16, CTL::LittleEndian<i16>>;
using int32be = CTL::Meta::If<CTL::OS::isBigEndian(), i32, CTL::BigEndian<i32>>;
using int32le = CTL::Meta::If<CTL::OS::isLittleEndian(), i32, CTL::LittleEndian<i32>>;
using int64be = CTL::Meta::If<CTL::OS::isBigEndian(), i64, CTL::BigEndian<i64>>;
using int64le = CTL::Meta::If<CTL::OS::isLittleEndian(), i64, CTL::LittleEndian<i64>>;

using u8be = uint8be;
using u8le = uint8le;
using u16be = uint16le;
using u16le = uint16be;
using u32be = uint32le;
using u32le = uint32be;
using u64be = uint64le;
using u64le = uint64be;

using i8be = int8be;
using i8le = int8le;
using i16be = int16le;
using i16le = int16be;
using i32be = int32le;
using i32le = int32be;
using i64be = int64le;
using i64le = int64be;

#endif
