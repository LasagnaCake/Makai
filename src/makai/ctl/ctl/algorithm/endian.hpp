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
	T out = 0;
	if (sizeof(T) == 1) return val;
	for (usize i = 0; i < sizeof(T) * 8; i += 8)
		out |= ((val >> (sizeof(T) * 8 - i - 8)) & 0xFF) << i;
	return out;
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

	constexpr Endian(T const val): val(convert(val))	{									}
	constexpr Endian& operator=(T const newVal)			{val = from(newVal); return *this;	}

	template <class T2, bool LE2>
	constexpr Endian(Endian<T2, LE2> const val): Endian(val.value())	{											}
	template <class T2, bool LE2>
	constexpr Endian& operator=(Endian<T2, LE2> const newVal)			{val = from(newVal.value()); return *this;	}

	constexpr T value() const	{return from(val);	}
	constexpr T id() const		{return val;		}

	constexpr operator T() const {return value();}

	constexpr Endian operator+(T const other) const {return value() + other;}
	constexpr Endian operator-(T const other) const {return value() - other;}
	constexpr Endian operator*(T const other) const {return value() * other;}
	constexpr Endian operator/(T const other) const {return value() / other;}
	constexpr Endian operator%(T const other) const {return value() % other;}
	constexpr Endian operator^(T const other) const {return value() ^ other;}
	constexpr Endian operator&(T const other) const {return value() & other;}
	constexpr Endian operator|(T const other) const {return value() | other;}
	constexpr Endian operator<<(T const other) const {return value() << other;}
	constexpr Endian operator>>(T const other) const {return value() >> other;}

	constexpr Endian& operator+=(T const other) {val = operator+(other); return *this;}
	constexpr Endian& operator-=(T const other) {val = operator-(other); return *this;}
	constexpr Endian& operator*=(T const other) {val = operator*(other); return *this;}
	constexpr Endian& operator/=(T const other) {val = operator/(other); return *this;}
	constexpr Endian& operator%=(T const other) {val = operator&(other); return *this;}
	constexpr Endian& operator^=(T const other) {val = operator^(other); return *this;}
	constexpr Endian& operator&=(T const other) {val = operator&(other); return *this;}
	constexpr Endian& operator|=(T const other) {val = operator|(other); return *this;}
	constexpr Endian& operator<<=(T const other) {val = operator<<(other); return *this;}
	constexpr Endian& operator>>=(T const other) {val = operator>>(other); return *this;}

	constexpr friend Endian operator+(T const other, Endian const self) const {return other + self.value();}
	constexpr friend Endian operator-(T const other, Endian const self) const {return other - self.value();}
	constexpr friend Endian operator*(T const other, Endian const self) const {return other * self.value();}
	constexpr friend Endian operator/(T const other, Endian const self) const {return other / self.value();}
	constexpr friend Endian operator%(T const other, Endian const self) const {return other % self.value();}
	constexpr friend Endian operator^(T const other, Endian const self) const {return other ^ self.value();}
	constexpr friend Endian operator&(T const other, Endian const self) const {return other & self.value();}
	constexpr friend Endian operator|(T const other, Endian const self) const {return other | self.value();}
	constexpr friend Endian operator<<(T const other, Endian const self) const {return other << self.value();}
	constexpr friend Endian operator>>(T const other, Endian const self) const {return other >> self.value();}

	constexpr Endian& operator++()		{val = from(value() + 1); return *this;							}
	constexpr Endian operator++(int)	{auto const prev = *this; val = from(value() + 1); return prev;	}

	constexpr Endian& operator--()		{val = from(value() - 1); return *this;							}
	constexpr Endian operator--(int)	{auto const prev = *this; val = from(value() - 1); return prev;	}

	constexpr Endian operator+() const	{return *this;			}
	constexpr Endian operator-() const	{return from(-value());	}

	constexpr bool operator==(T const other) const			{return value() == other;	}
	constexpr OrderType operator<=>(T const other) const	{return value() <=> other;	}

	template <class T2, bool LE2>
	constexpr bool operator==(Endian<T2, LE2> const other) const		{return value() == other.value();	}
	template <class T2, bool LE2>
	constexpr OrderType operator<=>(Endian<T2, LE2> const other) const	{return value() <=> other.value();	}

	constexpr static T from(T const val) {
		return toOSEndian<T, LE>(val);
	}

private:
	T val;
};

template <Type::Integer T> using LittleEndian	= Endian<T, true>;
template <Type::Integer T> using BigEndian		= Endian<T, false>;

template <Type::Integer T> using OSEndian = Endian<T, OS::isLittleEndian()>;
template <Type::Integer T> using NonOSEndian = Endian<T, OS::isBigEndian()>;

template <Type::Integer T> using AsBigEndian	= Meta::If<OS::isBigEndian(), T, BigEndian<T>>;
template <Type::Integer T> using AsLittleEndian	= Meta::If<OS::isLittleEndian(), T, LittleEndian<T>>;

CTL_NAMESPACE_END;

template <CTL::Type::Integer T> using be = CTL::AsBigEndian<T>;
template <CTL::Type::Integer T> using le = CTL::AsLittleEndian<T>;

using uint16be = be<u16>;
using uint16le = le<u16>;
using uint32be = be<u32>;
using uint32le = le<u32>;
using uint64be = be<u64>;
using uint64le = le<u64>;

using int16be = be<i16>;
using int16le = le<i16>;
using int32be = be<i32>;
using int32le = le<i32>;
using int64be = be<i64>;
using int64le = le<i64>;

using u16be = uint16be;
using u16le = uint16le;
using u32be = uint32be;
using u32le = uint32le;
using u64be = uint64be;
using u64le = uint64le;

using i16be = int16be;
using i16le = int16le;
using i32be = int32be;
using i32le = int32le;
using i64be = int64be;
using i64le = int64le;

#endif
