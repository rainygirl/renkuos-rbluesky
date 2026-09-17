# R Bluesky. Build on Haiku: make
#
# On an x86_gcc2 hybrid the app is built with the secondary x86 (gcc13)
# toolchain; it needs C++17 and has no Deskbar add-on to keep gcc2 for.

HOST_ARCH := $(shell getarch 2>/dev/null)
ifeq ($(HOST_ARCH),x86_gcc2)
ARCH_RUN := setarch x86
else
ARCH_RUN :=
endif

CXX ?= g++
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++17 -Wall -Wno-multichar -Wno-unused-parameter
LIBS := -lbe -lbnetapi -lnetwork -ltranslation -ltracker -lstdc++

BUILD := build
APP := $(BUILD)/RBluesky

SRCS := $(wildcard src/*.cpp)
OBJS := $(patsubst src/%.cpp,$(BUILD)/obj/%.o,$(SRCS))
DEPS := $(OBJS:.o=.d)

.PHONY: all clean run

all: $(APP)

$(BUILD)/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(ARCH_RUN) $(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(APP): $(OBJS) RBluesky.rdef assets/RBluesky.hvif
	$(ARCH_RUN) $(CXX) -o $@ $(OBJS) $(LIBS) -Xlinker -soname=_APP_
	rc -o $(BUILD)/RBluesky.rsrc RBluesky.rdef
	xres -o $@ $(BUILD)/RBluesky.rsrc
	mimeset -f $@
	@# mimeset only copies the resources into attributes when the registrar
	@# sniffs the file as an application, which it did not on every system
	@# tried; write the attributes Tracker and Deskbar read directly.
	addattr -t mime BEOS:TYPE application/x-vnd.Be-elfexecutable $@
	addattr -t mime BEOS:APP_SIG application/x-vnd.rainygirl-RBluesky $@
	addattr -f assets/RBluesky.hvif -c VICN BEOS:ICON $@

run: $(APP)
	./$(APP)

clean:
	rm -rf $(BUILD)

-include $(DEPS)
