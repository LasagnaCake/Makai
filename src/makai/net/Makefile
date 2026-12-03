ROOT := ../../..
include $(ROOT)/make/core.make

override prefix := $(call concat, $(prefix), net)

INCLUDES := $(INC_CURL) $(INC_SDL_NET)

.PHONY: debug release all
.ONESHELL:
.SHELLFLAGS = -ec

define MAKE_SUB
	$(call compile-all, file http sockinit)
endef

all: debug release

debug:
	$(MAKE_SUB)

release:
	$(MAKE_SUB)
