ROOT := ../../..
include $(ROOT)/make/core.make

override prefix := $(call concat, $(prefix), ffi)

INCLUDES := $(INC_FFI)

.PHONY: debug release all
.ONESHELL:
.SHELLFLAGS = -ec

define MAKE_SUB
	$(call compile-all, type method)
endef

all: debug release

debug:
	$(MAKE_SUB)

release:
	$(MAKE_SUB)
