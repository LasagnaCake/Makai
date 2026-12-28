#ifndef CTL_MEMORY_REFCOUNTED_H
#define CTL_MEMORY_REFCOUNTED_H

#include "core.hpp"

CTL_NAMESPACE_BEGIN

/// @brief Reference-Counted Memory.
namespace MX::RCM {
	struct [[CTL_PACKED_STRUCT]] Header {
		u32		refs;
		usize	size;
	};

	[[nodiscard, gnu::malloc, gnu::noinline]]
	pointer create(usize const sz) {
		if (!sz) return nullptr;
		auto px = (ref<Header>)malloc(sz+sizeof(Header));
		px->refs = 1;
		px->size = sz;
		return (pointer)(++px);
	}

	[[nodiscard, gnu::nonnull(1)]]
	pointer acquire(pointer px) {
		if (!px) return px;
		auto ph = (ref<Header>)(px-sizeof(Header));
		++ph->refs;
		return px;
	}

	[[nodiscard, gnu::nonnull(1)]]
	pointer release(pointer& px) {
		if (!px) return px;
		auto ph = (ref<Header>)(px-sizeof(Header));
		--ph->refs;
		if (!ph->refs) {
			free(px);
			return (px = nullptr);
		}
		return px;
	}
}

CTL_NAMESPACE_END

#endif // CTL_MEMORY_CORE_H
