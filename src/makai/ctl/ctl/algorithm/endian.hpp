#ifndef CTL_ALGORITHM_ENDIAN_H
#define CTL_ALGORITHM_ENDIAN_H

#include "../namespace.hpp"
#include "../typetraits/traits.hpp"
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
		ref<byte> bytes = (ref<bytes>)&out;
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
struct Endian {
	constexpr Endian(): val(0) {}

	constexpr Endian(T const val): val(convert(val))	{										}
	constexpr Endian& operator=(T const newVal)			{val = convert(newVal); return *this;	}

	template <class T2, bool LE2>
	constexpr Endian(Endian<T2, LE2> const val): Endian(val.value())	{												}
	template <class T2, bool LE2>
	constexpr Endian& operator=(Endian<T2, LE2> const newVal)			{val = convert(newVal.value()); return *this;	}

	constexpr T value() const {return convert(val);}

	constexpr operator T() const {return value();}

	constexpr T operator+(T const other) const {return val + other;}
	constexpr T operator-(T const other) const {return val - other;}
	constexpr T operator*(T const other) const {return val * other;}
	constexpr T operator/(T const other) const {return val / other;}
	constexpr T operator%(T const other) const {return val % other;}
	constexpr T operator^(T const other) const {return val ^ other;}
	constexpr T operator&(T const other) const {return val & other;}
	constexpr T operator|(T const other) const {return val | other;}

	constexpr Endian& operator+=(T const other) {val += other; return *this;}
	constexpr Endian& operator-=(T const other) {val -= other; return *this;}
	constexpr Endian& operator*=(T const other) {val *= other; return *this;}
	constexpr Endian& operator/=(T const other) {val /= other; return *this;}
	constexpr Endian& operator%=(T const other) {val %= other; return *this;}
	constexpr Endian& operator^=(T const other) {val ^= other; return *this;}
	constexpr Endian& operator&=(T const other) {val &= other; return *this;}
	constexpr Endian& operator|=(T const other) {val |= other; return *this;}

	constexpr Endian& operator++()		{val = convert(value() + 1); return *this;							}
	constexpr Endian operator++(int)	{auto const prev = *this; val = convert(value() + 1); return prev;	}

	constexpr Endian& operator--()		{val = convert(value() - 1); return *this;							}
	constexpr Endian operator--(int)	{auto const prev = *this; val = convert(value() - 1); return prev;	}

	constexpr Endian operator+() const	{return *this;				}
	constexpr Endian operator-() const	{return convert(-value());	}

private:
	constexpr static T convert(T const val) {
		return toOSEndian<T, LE>(val);
	}

	T val;
};

template <Type::Integer T> using LittleEndian	= Endian<T, true>;
template <Type::Integer T> using BigEndian		= Endian<T, false>;

CTL_NAMESPACE_END

#endif
