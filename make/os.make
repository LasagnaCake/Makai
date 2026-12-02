link-static = $(foreach lib,$(1), $(shell pkg-config --libs $(lib)))

SHARELIB := libcurl libSDL2 libOpenCL

ifeq ($(os),win)
link-shared = $(foreach lib,$(1), $(shell pkg-config --libs "$(strip $(lib)).dll"))
export OS_LIBS := -lole32 -loleaut32 -limm32 -lwinmm -lversion -lpowrprof -lcomdlg32 -lsetupapi -lgdi32 -ldwmapi -lbcrypt -ldbghelp -lws2_32
export EXEC_TYPE :=.exe
export DYNLIB_TYPE :=dll
export ADDLIBS :=
endif
ifeq ($(os),linux)
link-shared = $(foreach lib,$(1), -l:$(strip $(lib)).so)
export OS_LIBS :=
export ADDLIBS := $(call link-shared, $(SHARELIB))
export DYNLIB_TYPE :=so
endif
export LITE_BUILD_REQS := $(call link-static, libcrypto++ SDL2_net libOpenCL) $(call link-shared, $(SHARELIB))
